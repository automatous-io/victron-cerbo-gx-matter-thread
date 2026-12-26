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

// gx_readings.h
//
// Parsing and expiry of GX readings, and values calculated from them. The
// gx_*.h logic headers have no ESP-IDF dependency, so the host tests can
// include them.

#pragma once

#include <cmath>
#include <cstdint>
#include <cstring>
#include "cJSON.h"

namespace gx {

constexpr int kMaxPayload = 128;

// Valid ranges. Also advertised as the range of the Matter sensors.
constexpr int kMaxAbsWatts = 7500;    // Battery. Provisional: 500 A shunt at 15 V.
constexpr int kMaxVolts = 20;         // 12 V bank.
constexpr int kMaxSolarWatts = 3000;  // A 100 A charger gives about 1450 W into a 12 V bank.
constexpr int kMaxAcWatts = 7500;     // Provisional: MultiPlus size is not read.
constexpr int kMaxKwh = 1'000'000;

// How to interpret one GX value. ttl_us counts from receipt.
struct Rule {
    double min;
    double max;
    double scale;  // GX unit to stored integer unit.
    int64_t ttl_us;
};

// The GX publishes changes only, and solar can sit at 0 W all night. Values
// repeat on the 3-minute full refresh (gx_keepalive.h), so allow two of those.
// A lost connection clears all readings at once.
constexpr int64_t kLifetimeUs = 400'000'000;
constexpr Rule kPowerRule = {-kMaxAbsWatts, kMaxAbsWatts, 1000.0, kLifetimeUs};  // W to mW
constexpr Rule kVoltageRule = {0.0, kMaxVolts, 1000.0, kLifetimeUs};             // V to mV
constexpr Rule kSocRule = {0.0, 100.0, 2.0, kLifetimeUs};                        // % to Matter half-percent units
constexpr Rule kSolarRule = {0.0, kMaxSolarWatts, 1000.0, kLifetimeUs};          // W to mW
constexpr Rule kAcRule = {-kMaxAcWatts, kMaxAcWatts, 1000.0, kLifetimeUs};       // W to mW. A little below 0 is normal.
constexpr Rule kStageRule = {0.0, 1000.0, 1.0, kLifetimeUs};                     // Charging stage, see charger_done()
constexpr Rule kEnergyRule = {0.0, kMaxKwh, 1e6, kLifetimeUs};                   // Lifetime kWh to mWh

struct Frame {
    const char *topic;
    int topic_len;
    const char *data;
    int data_len;
    int total_len;
    int offset;
    bool retain;
};

inline bool topic_is(const Frame &f, const char *topic)
{
    return topic && f.topic && f.topic_len == static_cast<int>(std::strlen(topic)) &&
           std::memcmp(f.topic, topic, f.topic_len) == 0;
}

// Accepts one complete, live, in-range {"value": <number>} message.
inline bool parse_value(const Frame &f, const Rule &rule, int64_t *out)
{
    if (!out || !f.data || f.retain) {
        return false;
    }
    if (f.offset != 0 || f.data_len <= 0 || f.data_len > kMaxPayload || f.data_len != f.total_len) {
        return false;
    }
    // An embedded NUL would hide trailing bytes from the parser.
    if (std::memchr(f.data, '\0', f.data_len)) {
        return false;
    }
    char buf[kMaxPayload + 1];
    std::memcpy(buf, f.data, f.data_len);
    buf[f.data_len] = '\0';
    cJSON *root = cJSON_ParseWithOpts(buf, nullptr, true);
    const cJSON *value = root ? cJSON_GetObjectItemCaseSensitive(root, "value") : nullptr;
    const bool ok = cJSON_IsNumber(value) && std::isfinite(value->valuedouble) &&
                    value->valuedouble >= rule.min && value->valuedouble <= rule.max;
    if (ok) {
        *out = static_cast<int64_t>(std::llround(value->valuedouble * rule.scale));
    }
    cJSON_Delete(root);
    return ok;
}

// Last accepted value. Locking is up to the caller.
class Sample {
public:
    void set(int64_t value, int64_t now_us)
    {
        value_ = value;
        at_us_ = now_us;
        valid_ = true;
    }

    void clear() { valid_ = false; }

    bool read(int64_t now_us, int64_t ttl_us, int64_t *out) const
    {
        const int64_t age = now_us - at_us_;
        if (!out || !valid_ || age < 0 || age > ttl_us) {
            return false;
        }
        *out = value_;
        return true;
    }

private:
    int64_t value_ = 0;
    int64_t at_us_ = 0;
    bool valid_ = false;
};

constexpr int kMaxTotalWatts = kMaxSolarWatts + kMaxAcWatts + kMaxAbsWatts;

// A reading for the total. Counts as 0 if the system has no such device.
inline bool value_or_absent(bool known, bool absent, int64_t *value)
{
    if (!known && absent) {
        *value = 0;
    }
    return known || absent;
}

// Total load, AC and DC, including conversion losses: solar + shore - battery
// (positive while charging). Readings arrive at different times, so clamp at 0.
inline int64_t total_use_mw(int64_t solar_mw, int64_t shore_mw, int64_t battery_mw)
{
    const int64_t mw = solar_mw + shore_mw - battery_mw;
    return mw > 0 ? mw : 0;
}

// Integrates power samples into energy. Gaps over kMaxGapUs are not counted.
class EnergyMeter {
public:
    static constexpr int64_t kMaxGapUs = 10'000'000;

    void restore(int64_t mwh) { mwh_ = mwh; }

    void add(bool known, int64_t mw, int64_t now_us)
    {
        const int64_t elapsed = now_us - last_us_;
        if (known && last_known_ && elapsed > 0 && elapsed <= kMaxGapUs) {
            remainder_ += last_mw_ * elapsed;
            mwh_ += remainder_ / kMwUsPerMwh;
            remainder_ %= kMwUsPerMwh;
        }
        last_known_ = known;
        last_mw_ = mw;
        last_us_ = now_us;
    }

    int64_t mwh() const { return mwh_; }

private:
    static constexpr int64_t kMwUsPerMwh = 3'600'000'000;
    int64_t mwh_ = 0;
    int64_t remainder_ = 0;  // mW * microseconds
    int64_t last_mw_ = 0;
    int64_t last_us_ = 0;
    bool last_known_ = false;
};

// Battery level as brightness, 1-254. Rounded to a whole percent, then up, so
// Home shows the same percent whether it rounds or truncates. 1 reads as 0%.
inline uint8_t percent_as_level(int64_t half_percent)
{
    const int64_t percent = half_percent <= 0 ? 0 : half_percent >= 200 ? 100 : (half_percent + 1) / 2;
    return percent == 0 ? 1 : static_cast<uint8_t>((percent * 254 + 99) / 100);
}

// Follows a condition that has to last before it counts. The first one counts at
// once.
class HeldFlag {
public:
    static constexpr int64_t kHoldUs = 10'000'000;

    void reset() { known_ = value_ = changing_ = false; }
    bool value() const { return value_; }

    bool update(bool wanted, int64_t now_us)
    {
        if (!known_ || wanted == value_) {
            known_ = true;
            value_ = wanted;
            changing_ = false;
        } else if (!changing_) {
            changing_ = true;
            since_us_ = now_us;
        } else if (now_us - since_us_ >= kHoldUs) {
            value_ = wanted;
            changing_ = false;
        }
        return value_;
    }

private:
    int64_t since_us_ = 0;
    bool known_ = false;
    bool value_ = false;
    bool changing_ = false;
};

enum class Charging { kUnknown, kNo, kFull, kSolar, kShore };

// Charging stage of a solar charger or MultiPlus: 5 is float, 6 is storage.
inline bool charger_done(bool known, int64_t stage)
{
    return known && (stage == 5 || stage == 6);
}

// Whether the battery is charging, and from what. Separate start and stop limits
// and a hold time, so clouds and short loads do not toggle it.
class ChargeDetector {
public:
    static constexpr int64_t kStartMw = 10'000;
    static constexpr int64_t kStopMw = 5'000;

    // Shore power first feeds the AC loads. What is left over charges, so it is
    // shore if that is more than solar. Anything else, such as an alternator,
    // counts as solar. Pass 0 for unknown sources. Full: a charger is done and the
    // battery is not feeding the loads.
    Charging update(bool known, int64_t battery_mw, int64_t solar_mw, int64_t shore_mw, int64_t ac_out_mw,
                    bool done, int64_t now_us)
    {
        if (!known) {
            charging_.reset();
            shore_.reset();
            full_.reset();
            return Charging::kUnknown;
        }
        const int64_t loads_mw = ac_out_mw > 0 ? ac_out_mw : 0;
        const bool charging = charging_.update(battery_mw >= (charging_.value() ? kStopMw : kStartMw), now_us);
        const bool shore = shore_.update(shore_mw - loads_mw > solar_mw, now_us);
        const bool full = full_.update(done && battery_mw > -kStartMw, now_us);
        if (!charging) {
            return full ? Charging::kFull : Charging::kNo;
        }
        return shore ? Charging::kShore : Charging::kSolar;
    }

private:
    HeldFlag charging_;
    HeldFlag shore_;
    HeldFlag full_;
};

// Matter BatChargeLevel: 0 OK, 1 Warning, 2 Critical. Provisional thresholds.
inline uint8_t charge_level(bool known, int64_t half_percent)
{
    if (!known || half_percent > 40) {
        return 0;
    }
    return half_percent > 20 ? 1 : 2;
}

}  // namespace gx
