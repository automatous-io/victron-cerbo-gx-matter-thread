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

// gx_control.h
//
// Control logic for the writable GX values: MultiPlus mode and relays.

#pragma once

#include <cstdint>
#include "gx_readings.h"

namespace gx {

// vebus /Mode values, from Victron's dbus_modbustcp attributes.csv.
constexpr int64_t kModeChargerOnly = 1;
constexpr int64_t kModeInverterOnly = 2;
constexpr int64_t kModeOn = 3;
constexpr int64_t kModeOff = 4;
// Settings/Relay function. With any other value the relay belongs to an alarm,
// generator, pump or thermostat, but the GX still accepts writes to it.
constexpr int64_t kRelayManual = 2;

// Rarely change, so they rely on the 3-minute full refresh.
constexpr Rule kModeRule = {1.0, 4.0, 1.0, kLifetimeUs};
constexpr Rule kFlagRule = {0.0, 1.0, 1.0, kLifetimeUs};
constexpr Rule kRelayFunctionRule = {-1.0, 100.0, 1.0, kLifetimeUs};

inline bool inverter_on(int64_t mode)
{
    return mode == kModeOn || mode == kModeInverterOnly;
}

inline bool charger_on(int64_t mode)
{
    return mode == kModeOn || mode == kModeChargerOnly;
}

inline int64_t mode_for(bool inverter, bool charger)
{
    if (inverter) {
        return charger ? kModeOn : kModeInverterOnly;
    }
    return charger ? kModeChargerOnly : kModeOff;
}

// Inverter is the MultiPlus main switch: Off or On. Charger switches only the
// charger half. A command that matches the current state is ignored, so Inverter
// "on" does not re-enable a charger that was switched off.
inline int64_t inverter_target(int64_t mode, bool on)
{
    if (inverter_on(mode) == on) {
        return mode;
    }
    return on ? kModeOn : kModeOff;
}

inline int64_t charger_target(int64_t mode, bool on)
{
    return mode_for(inverter_on(mode), on);
}

// One writable GX value: last reported state and unconfirmed write. Locking is
// up to the caller.
class Setpoint {
public:
    static constexpr int64_t kConfirmUs = 10'000'000;
    enum class Event { kNone, kConfirmed, kTimedOut };

    Event update(bool known, int64_t value, int64_t now_us)
    {
        known_ = known;
        if (known) {
            reported_ = value;
            seen_ = true;
        }
        if (!pending_) {
            return Event::kNone;
        }
        if (known && value == target_) {
            pending_ = false;
            return Event::kConfirmed;
        }
        if (now_us - requested_at_us_ > kConfirmUs) {
            pending_ = false;
            return Event::kTimedOut;
        }
        return Event::kNone;
    }

    void request(int64_t target, int64_t now_us)
    {
        target_ = target;
        requested_at_us_ = now_us;
        pending_ = true;
    }

    bool live() const { return known_; }

    // Includes a write in flight. Otherwise two quick switches would both start
    // from the old mode, and the second would undo the first.
    bool effective(int64_t *out) const
    {
        if (!out || (!pending_ && !seen_)) {
            return false;
        }
        *out = pending_ ? target_ : reported_;
        return true;
    }

private:
    int64_t reported_ = 0;
    int64_t target_ = 0;
    int64_t requested_at_us_ = 0;
    bool known_ = false;
    bool seen_ = false;
    bool pending_ = false;
};

enum class Verdict { kWrite, kNoChange, kUnavailable, kLocked };

// A write needs a current value from the GX, and permission to change it.
inline Verdict decide(const Setpoint &setpoint, bool allowed, int64_t target)
{
    int64_t current = 0;
    if (!setpoint.live() || !setpoint.effective(&current)) {
        return Verdict::kUnavailable;
    }
    if (current == target) {
        return Verdict::kNoChange;
    }
    return allowed ? Verdict::kWrite : Verdict::kLocked;
}

}  // namespace gx
