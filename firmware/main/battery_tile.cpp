//
// Copyright 2026 AUTOMATOUS.IO
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//

// battery_tile.cpp
//
// Battery Charge tile: a color light, because Apple Home has no battery tile.
// Brightness is the battery percentage. Color: green charging from solar, blue
// from shore power, white full, red not charging. It stays on, because Home
// hides the brightness of a light that is off. Display only:
// commands are accepted and ignored, nothing is written to the GX. Runs on the
// Matter thread.

#include <esp_log.h>
#include <esp_matter.h>
#include <esp_timer.h>
#include <app-common/zap-generated/attributes/Accessors.h>
#include <app/CommandHandler.h>
#include <app/reporting/reporting.h>
#include "battery_tile.h"
#include "gx_io.h"
#include "gx_readings.h"
#include "matter_bridge.h"

using namespace chip;
using namespace chip::app::Clusters;
namespace SM = esp_matter;
using ImStatus = Protocols::InteractionModel::Status;

static const char *TAG = "battery_tile";
static EndpointId tile = kInvalidEndpointId;
static int resend = 0;

// Hue and saturation in steps of 1/254, x and y (CIE 1931) in steps of 1/65536.
struct Color {
    uint8_t hue;
    uint8_t saturation;
    uint16_t x;
    uint16_t y;
};
static constexpr Color kGreen = {85, 254, 19661, 39322};
static constexpr Color kBlue = {170, 254, 9830, 3932};
static constexpr Color kRed = {0, 254, 41943, 21627};
static constexpr Color kWhite = {21, 4, 20493, 21561};

static const Color &color_of(gx::Charging charging)
{
    switch (charging) {
    case gx::Charging::kSolar:
        return kGreen;
    case gx::Charging::kShore:
        return kBlue;
    case gx::Charging::kNo:
        return kRed;
    default:  // Full, or unknown.
        return kWhite;
    }
}

static const char *text_of(gx::Charging charging)
{
    switch (charging) {
    case gx::Charging::kSolar:
        return "charging from solar";
    case gx::Charging::kShore:
        return "charging from shore power";
    case gx::Charging::kNo:
        return "not charging";
    case gx::Charging::kFull:
        return "full";
    default:
        return "power unknown";
    }
}

static constexpr uint8_t kHueSaturationMode = 0;

// Called before the default handler. An error return skips it, so the light
// never changes.
static esp_err_t on_command(const app::ConcreteCommandPath &path, TLV::TLVReader &, void *opaque)
{
    if (path.mEndpointId != tile) {
        return ESP_OK;
    }
    // Home shows the tapped state right away. Report the real one again on the
    // next two ticks.
    resend = 2;
    ESP_LOGI(TAG, "Tap ignored, this tile only shows the battery");
    if (opaque) {
        static_cast<app::CommandHandler *>(opaque)->AddStatus(path, ImStatus::Success);
    }
    return ESP_FAIL;
}

static esp_err_t ignore_commands(SM::endpoint_t *endpoint, ClusterId cluster_id)
{
    auto *cluster = SM::cluster::get(endpoint, cluster_id);
    auto *command = cluster ? SM::command::get_first(cluster) : nullptr;
    if (!command) {
        return ESP_FAIL;
    }
    for (; command; command = SM::command::get_next(command)) {
        SM::command::set_user_callback(command, on_command);
    }
    return ESP_OK;
}

// An extended color light without color temperature, which would make Home offer
// Adaptive Lighting. Hue and saturation, because Home does not use x and y.
static SM::endpoint_t *create_color_light(SM::node_t *node)
{
    namespace Type = SM::endpoint::extended_color_light;
    namespace Cl = SM::cluster;
    Type::config_t config;
    config.on_off.on_off = false;
    config.on_off_lighting.start_up_on_off = nullptr;
    config.color_control.color_mode = kHueSaturationMode;
    config.color_control.enhanced_color_mode = kHueSaturationMode;
    config.color_control_xy.current_x = kWhite.x;
    config.color_control_xy.current_y = kWhite.y;
    Cl::color_control::feature::hue_saturation::config_t hue_saturation;
    hue_saturation.current_hue = kWhite.hue;
    hue_saturation.current_saturation = kWhite.saturation;

    auto *endpoint = SM::endpoint::create(node, SM::ENDPOINT_FLAG_BRIDGE, nullptr);
    if (!endpoint || !Cl::descriptor::create(endpoint, &config.descriptor, SM::CLUSTER_FLAG_SERVER) ||
        SM::endpoint::add_device_type(endpoint, Type::get_device_type_id(), Type::get_device_type_version()) !=
            ESP_OK) {
        return nullptr;
    }
    auto *identify = Cl::identify::create(endpoint, &config.identify, SM::CLUSTER_FLAG_SERVER);
    auto *groups = Cl::groups::create(endpoint, &config.groups, SM::CLUSTER_FLAG_SERVER);
    auto *on_off = Cl::on_off::create(endpoint, &config.on_off, SM::CLUSTER_FLAG_SERVER);
    auto *level = Cl::level_control::create(endpoint, &config.level_control, SM::CLUSTER_FLAG_SERVER);
    auto *color = Cl::color_control::create(endpoint, &config.color_control, SM::CLUSTER_FLAG_SERVER);
    auto *scenes = Cl::scenes_management::create(endpoint, &config.scenes_management, SM::CLUSTER_FLAG_SERVER);
    if (!identify || !groups || !on_off || !level || !color || !scenes) {
        return nullptr;
    }
    Cl::identify::command::create_trigger_effect(identify);
    Cl::on_off::command::create_on(on_off);
    Cl::on_off::command::create_toggle(on_off);
    Cl::color_control::attribute::create_remaining_time(color, 0);
    Cl::color_control::command::create_stop_move_step(color);
    Cl::scenes_management::command::create_copy_scene(scenes);
    Cl::scenes_management::command::create_copy_scene_response(scenes);
    if (Cl::on_off::feature::lighting::add(on_off, &config.on_off_lighting) != ESP_OK ||
        Cl::level_control::feature::on_off::add(level) != ESP_OK ||
        Cl::level_control::feature::lighting::add(level, &config.level_control_lighting) != ESP_OK ||
        Cl::color_control::feature::hue_saturation::add(color, &hue_saturation) != ESP_OK ||
        Cl::color_control::feature::xy::add(color, &config.color_control_xy) != ESP_OK) {
        return nullptr;
    }
    return endpoint;
}

esp_err_t create_battery_tile(SM::node_t *node)
{
    auto *endpoint = create_color_light(node);
    if (!endpoint || ignore_commands(endpoint, OnOff::Id) != ESP_OK ||
        ignore_commands(endpoint, LevelControl::Id) != ESP_OK ||
        ignore_commands(endpoint, ColorControl::Id) != ESP_OK) {
        return ESP_FAIL;
    }
    tile = SM::endpoint::get_id(endpoint);
    return make_bridged(endpoint, "Battery Charge", "Battery monitor", gx::Source::kBattery);
}

static bool set_color_attribute(AttributeId id, esp_matter_attr_val_t value)
{
    return SM::attribute::update(tile, ColorControl::Id, id, &value) == ESP_OK;
}

static void show_charging(gx::Charging charging)
{
    namespace Id = ColorControl::Attributes;
    const Color &color = color_of(charging);
    uint8_t hue = 0, saturation = 0;
    if (Id::CurrentHue::Get(tile, &hue) == ImStatus::Success &&
        Id::CurrentSaturation::Get(tile, &saturation) == ImStatus::Success && hue == color.hue &&
        saturation == color.saturation) {
        return;
    }
    // Hue last: a failed update is tried again on the next tick.
    if (!set_color_attribute(Id::CurrentX::Id, esp_matter_uint16(color.x)) ||
        !set_color_attribute(Id::CurrentY::Id, esp_matter_uint16(color.y)) ||
        !set_color_attribute(Id::CurrentSaturation::Id, esp_matter_uint8(color.saturation)) ||
        !set_color_attribute(Id::CurrentHue::Id, esp_matter_uint8(color.hue))) {
        ESP_LOGE(TAG, "Color update failed");
    } else {
        ESP_LOGI(TAG, "Battery %s", text_of(charging));
    }
}

// Called once a second. Off while the battery level is unknown.
void sync_battery_tile()
{
    int64_t half_percent = 0;
    const bool known = read_gx_soc_half_percent(&half_percent);
    if (known) {
        const uint8_t level = gx::percent_as_level(half_percent);
        app::DataModel::Nullable<uint8_t> shown;
        if (LevelControl::Attributes::CurrentLevel::Get(tile, shown) != ImStatus::Success || shown.IsNull() ||
            shown.Value() != level) {
            auto value = esp_matter_nullable_uint8(nullable<uint8_t>(level));
            if (SM::attribute::update(tile, LevelControl::Id, LevelControl::Attributes::CurrentLevel::Id,
                                      &value) != ESP_OK) {
                ESP_LOGE(TAG, "Level update failed");
            } else {
                ESP_LOGI(TAG, "Battery %.1f %%, shown as level %u of 254", half_percent / 2.0,
                         static_cast<unsigned>(level));
            }
        }
    }
    static gx::ChargeDetector detector;
    int64_t battery_mw = 0, solar_mw = 0, shore_mw = 0, ac_out_mw = 0;
    const bool power_known = read_gx_power_mw(&battery_mw);
    read_gx_solar_mw(&solar_mw);  // Stay 0 if unknown.
    read_gx_shore_mw(&shore_mw);
    read_gx_ac_out_mw(&ac_out_mw);
    int64_t solar_stage = 0, vebus_stage = 0;
    const bool solar_known = read_gx_solar_stage(&solar_stage);
    const bool vebus_known = read_gx_vebus_stage(&vebus_stage);
    const bool done = gx::charger_done(solar_known, solar_stage) || gx::charger_done(vebus_known, vebus_stage);
    show_charging(detector.update(power_known, battery_mw, solar_mw, shore_mw, ac_out_mw, done,
                                  esp_timer_get_time()));
    bool on = false;
    if (OnOff::Attributes::OnOff::Get(tile, &on) != ImStatus::Success || on != known) {
        auto value = esp_matter_bool(known);
        if (SM::attribute::update(tile, OnOff::Id, OnOff::Attributes::OnOff::Id, &value) != ESP_OK) {
            ESP_LOGE(TAG, "State update failed");
        }
    }
    if (resend > 0) {
        --resend;
        MatterReportingAttributeChangeCallback(tile, OnOff::Id, OnOff::Attributes::OnOff::Id);
        MatterReportingAttributeChangeCallback(tile, LevelControl::Id,
                                               LevelControl::Attributes::CurrentLevel::Id);
        MatterReportingAttributeChangeCallback(tile, ColorControl::Id, ColorControl::Attributes::CurrentHue::Id);
        MatterReportingAttributeChangeCallback(tile, ColorControl::Id,
                                               ColorControl::Attributes::CurrentSaturation::Id);
    }
}
