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

// gx_details.h
//
// Model, serial number and firmware version of each Victron device, read from
// the GX.

#pragma once

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string_view>
#include "gx_readings.h"

namespace gx {

// Device a value comes from. kNone: calculated by the bridge.
enum class Source { kBattery, kSolar, kVebus, kGx, kNone };
constexpr int kSourceCount = 4;

struct Details {
    char model[33] = {};  // Matter limit: 32 characters for model and serial.
    char serial[33] = {};
    char firmware[17] = {};

    bool operator==(const Details &o) const
    {
        return !std::strcmp(model, o.model) && !std::strcmp(serial, o.serial) &&
               !std::strcmp(firmware, o.firmware);
    }

    bool operator!=(const Details &o) const { return !(*this == o); }
};

enum class Detail { kModel, kSerial, kFirmware };

struct DetailPath {
    Source source;
    Detail detail;
    const char *path;
};

// Paths on a Cerbo-S GX with Venus OS v3.86. The GX does not answer for missing
// ones.
constexpr DetailPath kDetailPaths[] = {
    {Source::kBattery, Detail::kModel, "ProductName"},
    {Source::kBattery, Detail::kSerial, "Serial"},
    {Source::kBattery, Detail::kFirmware, "FirmwareVersion"},
    {Source::kSolar, Detail::kModel, "ProductName"},
    {Source::kSolar, Detail::kSerial, "Serial"},
    {Source::kSolar, Detail::kFirmware, "FirmwareVersion"},
    {Source::kVebus, Detail::kModel, "ProductName"},
    {Source::kVebus, Detail::kSerial, "Devices/0/SerialNumber"},
    {Source::kVebus, Detail::kFirmware, "FirmwareVersion"},
    {Source::kGx, Detail::kModel, "platform/0/Device/Model"},
    {Source::kGx, Detail::kSerial, "platform/0/Device/HQSerialNumber"},
    {Source::kGx, Detail::kFirmware, "platform/0/Firmware/Installed/Version"},
};
constexpr int kDetailCount = sizeof(kDetailPaths) / sizeof(kDetailPaths[0]);

// Copies printable ASCII. Text that does not fit is cut at a word with
// `shorten`, rejected without.
inline bool copy_text(std::string_view text, char *out, size_t size, bool shorten)
{
    while (!text.empty() && text.front() == ' ') {
        text.remove_prefix(1);
    }
    if (text.size() >= size) {
        const size_t space = shorten ? text.substr(0, size).rfind(' ') : std::string_view::npos;
        if (space == std::string_view::npos) {
            return false;
        }
        text = text.substr(0, space);
    }
    while (!text.empty() && text.back() == ' ') {
        text.remove_suffix(1);
    }
    if (text.empty()) {
        return false;
    }
    for (char c : text) {
        if (c < 32 || c > 126) {
            return false;
        }
    }
    std::memcpy(out, text.data(), text.size());
    out[text.size()] = '\0';
    return true;
}

// Versions are hex digits: 0x0168 is v1.68 (solar charger, battery monitor),
// 0x0430 is 430 (MultiPlus). Newer devices append a release byte, 0xFF for a
// final release. Anything else is rejected.
inline bool firmware_text(Source source, double value, char *out, size_t size)
{
    if (!(value >= 1 && value <= 0xFFFFFF) || value != static_cast<double>(static_cast<uint32_t>(value))) {
        return false;
    }
    auto n = static_cast<uint32_t>(value);
    if (n > 0xFFFF) {
        if (source == Source::kVebus || (n & 0xFF) != 0xFF) {
            return false;
        }
        n >>= 8;
    }
    for (uint32_t rest = n; rest; rest >>= 4) {
        if ((rest & 0xF) > 9) {
            return false;
        }
    }
    const int length = source == Source::kVebus
                           ? std::snprintf(out, size, "%x", static_cast<unsigned>(n))
                           : std::snprintf(out, size, "v%x.%02x", static_cast<unsigned>(n >> 8),
                                           static_cast<unsigned>(n & 0xFF));
    return length > 0 && length < static_cast<int>(size);
}

// Parses one message into `details`. False if there is no usable value,
// `details` is unchanged then.
inline bool parse_detail(const Frame &f, const DetailPath &path, Details *details)
{
    if (!f.data || f.retain || f.offset != 0 || f.data_len <= 0 || f.data_len > kMaxPayload ||
        f.data_len != f.total_len) {
        return false;
    }
    cJSON *root = cJSON_ParseWithLength(f.data, static_cast<size_t>(f.data_len));
    const cJSON *value = root ? cJSON_GetObjectItemCaseSensitive(root, "value") : nullptr;
    bool ok = false;
    if (cJSON_IsString(value)) {
        char *out = path.detail == Detail::kModel    ? details->model
                    : path.detail == Detail::kSerial ? details->serial
                                                     : details->firmware;
        const size_t size = path.detail == Detail::kModel    ? sizeof(details->model)
                            : path.detail == Detail::kSerial ? sizeof(details->serial)
                                                             : sizeof(details->firmware);
        ok = copy_text(value->valuestring, out, size, path.detail == Detail::kModel);
    } else if (cJSON_IsNumber(value) && path.detail == Detail::kFirmware) {
        char text[sizeof(details->firmware)] = {};
        ok = firmware_text(path.source, value->valuedouble, text, sizeof(text));
        if (ok) {
            std::memcpy(details->firmware, text, sizeof(text));
        }
    }
    cJSON_Delete(root);
    return ok;
}

}  // namespace gx
