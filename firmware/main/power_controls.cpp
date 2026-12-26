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

// power_controls.cpp
//
// Inverter, Charger, Relay 1 and Relay 2 outlets. They follow the state the GX
// reports. Only a command from Home causes a write, never start-up or a sync.
// Runs on the Matter thread.

#include <esp_log.h>
#include <esp_matter.h>
#include <esp_timer.h>
#include <app-common/zap-generated/attributes/Accessors.h>
#include <app/CommandHandler.h>
#include "gx_control.h"
#include "gx_io.h"
#include "matter_bridge.h"
#include "power_controls.h"
#include "power_sensors.h"

using namespace chip;
using namespace chip::app::Clusters;
namespace SM = esp_matter;
using ImStatus = Protocols::InteractionModel::Status;

static const char *TAG = "controls";

enum ControlId { kInverter, kCharger, kRelay1, kRelay2, kControlCount };

struct Control {
    const char *name;
    const char *product;
    gx::Source source;
    bool initially_on;
    EndpointId endpoint;
};

static Control controls[kControlCount] = {
    {"Inverter", "MultiPlus inverter", gx::Source::kVebus, true, kInvalidEndpointId},
    {"Charger", "MultiPlus charger", gx::Source::kVebus, true, kInvalidEndpointId},
    {"Relay 1", "GX relay 1", gx::Source::kGx, false, kInvalidEndpointId},
    {"Relay 2", "GX relay 2", gx::Source::kGx, false, kInvalidEndpointId},
};
static gx::Setpoint mode, relays[2];

static bool is_relay(int id)
{
    return id >= kRelay1;
}

static void refresh_one(gx::Setpoint &setpoint, const char *name, bool known, int64_t value)
{
    switch (setpoint.update(known, value, esp_timer_get_time())) {
    case gx::Setpoint::Event::kConfirmed:
        ESP_LOGI(TAG, "%s: the GX confirms %lld", name, static_cast<long long>(value));
        break;
    case gx::Setpoint::Event::kTimedOut:
        ESP_LOGW(TAG, "%s: the GX did not change; showing its real state again", name);
        break;
    default:
        break;
    }
}

static void refresh()
{
    int64_t value = 0;
    bool known = read_gx_mode(&value);
    refresh_one(mode, "Inverter/charger mode", known, value);
    for (int i = 0; i < 2; ++i) {
        known = read_gx_relay(i, &value);
        refresh_one(relays[i], controls[kRelay1 + i].name, known, value);
    }
}

static bool shown_state(int id, bool *on)
{
    int64_t value = 0;
    if (!is_relay(id) && gx_device_absent(gx::Source::kVebus)) {
        *on = false;  // No MultiPlus: off, not the start-up state.
        return true;
    }
    if (!(is_relay(id) ? relays[id - kRelay1] : mode).effective(&value)) {
        return false;
    }
    *on = is_relay(id) ? value == 1 : id == kInverter ? gx::inverter_on(value) : gx::charger_on(value);
    return true;
}

static bool switch_control(int id, bool on)
{
    refresh();
    const int relay = id - kRelay1;
    gx::Setpoint &setpoint = is_relay(id) ? relays[relay] : mode;
    int64_t target = on, current = 0, setting = 0;
    bool allowed = false;
    if (is_relay(id)) {
        allowed = read_gx_relay_function(relay, &setting) && setting == gx::kRelayManual;
    } else {
        if (setpoint.effective(&current)) {
            target = id == kInverter ? gx::inverter_target(current, on) : gx::charger_target(current, on);
        }
        allowed = !read_gx_mode_adjustable(&setting) ||
                  setting != 0;  // Missing means adjustable, same as Victron's screen.
    }
    switch (gx::decide(setpoint, allowed, target)) {
    case gx::Verdict::kWrite:
        ESP_LOGW(TAG, "%s: Home asked for %s", controls[id].name, on ? "ON" : "OFF");
        setpoint.request(target, esp_timer_get_time());
        queue_gx_write(is_relay(id) ? static_cast<GxWritable>(kGxRelay1 + relay) : kGxMode,
                       static_cast<int>(target));
        return true;
    case gx::Verdict::kNoChange:
        ESP_LOGI(TAG, "%s: already %s", controls[id].name, on ? "ON" : "OFF");
        return true;
    case gx::Verdict::kUnavailable:
        ESP_LOGW(TAG, "%s: refused, the GX is not reporting its state yet", controls[id].name);
        return false;
    case gx::Verdict::kLocked:
        ESP_LOGW(TAG, "%s: refused, %s", controls[id].name,
                 is_relay(id) ? "its function on the GX is not known to be Manual"
                              : "the GX says the mode cannot be changed remotely");
        return false;
    }
    return false;
}

// Called before the default On/Off handler. An error return skips it, so a
// refused tile keeps its state.
static esp_err_t on_command(const app::ConcreteCommandPath &path, TLV::TLVReader &, void *opaque)
{
    for (int id = 0; id < kControlCount; ++id) {
        if (controls[id].endpoint != path.mEndpointId) {
            continue;
        }
        bool on = false, supported = true;
        switch (path.mCommandId) {
        case OnOff::Commands::On::Id:
        case OnOff::Commands::OnWithRecallGlobalScene::Id:
            on = true;
            break;
        case OnOff::Commands::Off::Id:
        case OnOff::Commands::OffWithEffect::Id:
            break;
        case OnOff::Commands::Toggle::Id:
            supported = OnOff::Attributes::OnOff::Get(path.mEndpointId, &on) == ImStatus::Success;
            on = !on;
            break;
        default:
            supported = false;
            break;  // OnWithTimedOff would switch off without a command.
        }
        if (supported && switch_control(id, on)) {
            return ESP_OK;
        }
        if (opaque) {
            static_cast<app::CommandHandler *>(opaque)->AddStatus(path, ImStatus::Failure);
        }
        return ESP_FAIL;
    }
    return ESP_OK;
}

static void show(EndpointId endpoint, bool on)
{
    bool current = false;
    if (OnOff::Attributes::OnOff::Get(endpoint, &current) == ImStatus::Success && current == on) {
        return;
    }
    auto value = esp_matter_bool(on);
    if (SM::attribute::update(endpoint, OnOff::Id, OnOff::Attributes::OnOff::Id, &value) != ESP_OK) {
        ESP_LOGE(TAG, "Endpoint %u: state update failed", static_cast<unsigned>(endpoint));
    }
}

// Called once a second.
void sync_power_controls()
{
    refresh();
    for (int id = 0; id < kControlCount; ++id) {
        bool on = false;
        if (shown_state(id, &on)) {
            show(controls[id].endpoint, on);
        }
    }
}

esp_err_t create_power_controls(SM::node_t *node)
{
    static constexpr CommandId kCommands[] = {
        OnOff::Commands::On::Id,
        OnOff::Commands::Off::Id,
        OnOff::Commands::Toggle::Id,
        OnOff::Commands::OffWithEffect::Id,
        OnOff::Commands::OnWithRecallGlobalScene::Id,
        OnOff::Commands::OnWithTimedOff::Id,
    };
    for (int id = 0; id < kControlCount; ++id) {
        SM::endpoint::on_off_plug_in_unit::config_t config;
        config.on_off.on_off = controls[id].initially_on;
        config.on_off_lighting.start_up_on_off = nullptr;
        auto *endpoint =
            SM::endpoint::on_off_plug_in_unit::create(node, &config, SM::ENDPOINT_FLAG_BRIDGE, nullptr);
        auto *cluster = endpoint ? SM::cluster::get(endpoint, OnOff::Id) : nullptr;
        if (!cluster) {
            return ESP_FAIL;
        }
        for (CommandId command_id : kCommands) {
            auto *command = SM::command::get(cluster, command_id, SM::COMMAND_FLAG_ACCEPTED);
            if (!command) {
                return ESP_FAIL;  // Without the callback, commands bypass the checks.
            }
            SM::command::set_user_callback(command, on_command);
        }
        controls[id].endpoint = SM::endpoint::get_id(endpoint);
        if (id == kInverter &&
            (create_inverter_sensor(endpoint) != ESP_OK || create_battery_source(endpoint) != ESP_OK)) {
            return ESP_FAIL;
        }
        if (id == kCharger && create_shore_sensor(endpoint) != ESP_OK) {
            return ESP_FAIL;
        }
        if (make_bridged(endpoint, controls[id].name, controls[id].product, controls[id].source) != ESP_OK) {
            return ESP_FAIL;
        }
    }
    return ESP_OK;
}
