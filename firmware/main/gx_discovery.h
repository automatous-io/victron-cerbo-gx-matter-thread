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

// gx_discovery.h
//
// Finds the device numbers of the battery monitor, solar charger and MultiPlus.
// They differ between systems.

#pragma once

#include <cstdint>
#include <string_view>
#include "gx_readings.h"

namespace gx {

// Subscribed under N/<VRM ID>/. Every device has a ProductId (Victron
// dbus-flashmq docs). The two system values are the GX's selection
// (dbus-systemcalc-py).
constexpr const char *kDiscoveryPaths[] = {
    "battery/+/ProductId",           "solarcharger/+/ProductId", "vebus/+/ProductId",
    "system/0/ActiveBatteryService", "system/0/VebusInstance",   "full_publish_completed",
};

struct Devices {
    int battery = -1;  // -1: not found or ambiguous.
    int solar = -1;
    int vebus = -1;

    bool operator==(const Devices &o) const
    {
        return battery == o.battery && solar == o.solar && vebus == o.vebus;
    }

    bool operator!=(const Devices &o) const { return !(*this == o); }
};

struct Finding {
    enum Kind { kNotDiscovery, kNothing, kBattery, kSolar, kVebus, kActiveBattery, kActiveVebus, kComplete };

    Kind kind = kNotDiscovery;
    int number = -1;
};

inline bool parse_device_number(std::string_view text, int *out)
{
    if (text.empty() || text.size() > 9) {
        return false;
    }
    int n = 0;
    for (char c : text) {
        if (c < '0' || c > '9') {
            return false;
        }
        n = n * 10 + (c - '0');
    }
    *out = n;
    return true;
}

// kNothing: no usable value, e.g. null for a removed device.
inline Finding parse_finding(const Frame &f, std::string_view portal)
{
    constexpr Rule kAnyNumber = {0.0, 1e12, 1.0, 0};
    if (!f.topic || f.topic_len <= 0) {
        return {};
    }
    std::string_view topic(f.topic, static_cast<size_t>(f.topic_len));
    const auto skip = [&topic](std::string_view prefix) {
        if (topic.substr(0, prefix.size()) != prefix) {
            return false;
        }
        topic.remove_prefix(prefix.size());
        return true;
    };
    if (!skip("N/") || !skip(portal) || !skip("/")) {
        return {};
    }
    if (topic == "full_publish_completed") {
        return {Finding::kComplete, -1};
    }

    int64_t value = 0;
    int number = -1;
    if (topic == "system/0/VebusInstance") {
        if (!parse_value(f, kAnyNumber, &value) || value > 999'999'999) {
            return {Finding::kNothing, -1};
        }
        return {Finding::kActiveVebus, static_cast<int>(value)};
    }
    if (topic == "system/0/ActiveBatteryService") {
        // {"value":"com.victronenergy.battery/277"}. Other services, such as
        // vebus, can be the monitor too.
        if (!f.data || f.retain || f.offset != 0 || f.data_len <= 0 || f.data_len > kMaxPayload ||
            f.data_len != f.total_len) {
            return {Finding::kNothing, -1};
        }
        cJSON *root = cJSON_ParseWithLength(f.data, static_cast<size_t>(f.data_len));
        const cJSON *service = root ? cJSON_GetObjectItemCaseSensitive(root, "value") : nullptr;
        Finding result{Finding::kNothing, -1};
        if (cJSON_IsString(service) && service->valuestring[0]) {
            constexpr std::string_view kBatteryService = "com.victronenergy.battery/";
            const std::string_view name = service->valuestring;
            result.kind = Finding::kActiveBattery;
            if (name.substr(0, kBatteryService.size()) == kBatteryService &&
                parse_device_number(name.substr(kBatteryService.size()), &number)) {
                result.number = number;
            }
        }
        cJSON_Delete(root);
        return result;
    }

    const Finding::Kind kind = skip("battery/")        ? Finding::kBattery
                               : skip("solarcharger/") ? Finding::kSolar
                               : skip("vebus/")        ? Finding::kVebus
                                                       : Finding::kNotDiscovery;
    const size_t slash = topic.find('/');
    if (kind == Finding::kNotDiscovery || slash == std::string_view::npos ||
        topic.substr(slash) != "/ProductId" || !parse_device_number(topic.substr(0, slash), &number)) {
        return {};
    }
    if (!parse_value(f, kAnyNumber, &value)) {
        return {Finding::kNothing, -1};
    }
    return {kind, number};
}

// Findings of one MQTT session. Locking is up to the caller.
class Finder {
public:
    void apply(const Finding &f)
    {
        switch (f.kind) {
        case Finding::kNotDiscovery:
        case Finding::kNothing:
            return;
        case Finding::kBattery:
            batteries_.add(f.number);
            break;
        case Finding::kSolar:
            solars_.add(f.number);
            break;
        case Finding::kVebus:
            vebuses_.add(f.number);
            break;
        case Finding::kActiveBattery:
            active_battery_ = f.number;
            break;
        case Finding::kActiveVebus:
            active_vebus_ = f.number;
            break;
        case Finding::kComplete:
            complete_ = true;
            break;
        }
        heard_ = true;
    }

    bool heard() const { return heard_; }  // The GX answered for this VRM ID.

    bool complete() const { return complete_; }  // full_publish_completed received.

    int batteries() const { return batteries_.count; }

    int solars() const { return solars_.count; }

    int vebuses() const { return vebuses_.count; }

    // The GX has sent everything and there is none. False while unknown, and
    // with several to choose from.
    bool no_solar() const { return complete_ && solars_.count == 0; }

    bool no_vebus() const { return complete_ && vebuses_.count == 0 && active_vebus_ < 0; }

    // Battery monitor and MultiPlus: the GX's selection, or the only one
    // present. Several without a selection: none, so the wrong inverter is
    // never switched. Solar charger: lowest number.
    Devices devices() const
    {
        Devices d;
        d.battery = active_battery_ >= 0 ? active_battery_ : batteries_.count == 1 ? batteries_.lowest : -1;
        d.vebus = active_vebus_ >= 0 ? active_vebus_ : vebuses_.count == 1 ? vebuses_.lowest : -1;
        d.solar = solars_.lowest;
        return d;
    }

private:
    struct Set {
        int numbers[8] = {};
        int count = 0;
        int lowest = -1;

        void add(int number)
        {
            for (int i = 0; i < count; ++i) {
                if (numbers[i] == number) {
                    return;
                }
            }
            if (count == 8) {
                return;
            }
            numbers[count++] = number;
            if (lowest < 0 || number < lowest) {
                lowest = number;
            }
        }
    };

    Set batteries_, solars_, vebuses_;
    int active_battery_ = -1;
    int active_vebus_ = -1;
    bool heard_ = false;
    bool complete_ = false;
};

}  // namespace gx
