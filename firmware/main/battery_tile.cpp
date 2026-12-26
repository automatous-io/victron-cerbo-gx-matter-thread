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
// Battery Charge tile: battery percentage as the brightness of a light, because
// Apple Home has no battery tile. Display only: commands are accepted and
// ignored, nothing is written to the GX. Runs on the Matter thread.

#include <esp_log.h>
#include <esp_matter.h>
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
    ESP_LOGI(TAG, "Tap ignored, this tile only shows the battery level");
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

esp_err_t create_battery_tile(SM::node_t *node)
{
    SM::endpoint::dimmable_light::config_t config;
    config.on_off.on_off = false;
    config.on_off_lighting.start_up_on_off = nullptr;
    auto *endpoint = SM::endpoint::dimmable_light::create(node, &config, SM::ENDPOINT_FLAG_BRIDGE, nullptr);
    if (!endpoint || ignore_commands(endpoint, OnOff::Id) != ESP_OK ||
        ignore_commands(endpoint, LevelControl::Id) != ESP_OK) {
        return ESP_FAIL;
    }
    tile = SM::endpoint::get_id(endpoint);
    return make_bridged(endpoint, "Battery Charge", "Battery monitor", gx::Source::kBattery);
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
    }
}
