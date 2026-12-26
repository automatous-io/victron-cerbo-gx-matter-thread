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

// gx_keepalive.h
//
// Schedule for the GX keepalive. The GX stops publishing 60 s after the last
// one. Sent every 30 s, every sixth as a request for all values. Timing follows
// ha-victron-mqtt by tomer-w: https://github.com/tomer-w/ha-victron-mqtt

#pragma once

#include <cstdint>

namespace gx {

// One per MQTT session. Start after subscribing: the GX sends all values right
// after a full request.
class KeepAlive {
public:
    static constexpr int64_t kIntervalUs = 30'000'000;
    static constexpr int64_t kRetryUs = 5'000'000;
    static constexpr int kFullEvery = 6;  // Every 3 minutes, see kLifetimeUs.
    enum class Due { kNothing, kRenew, kFull };

    Due due(int64_t now_us) const
    {
        if (now_us < next_us_) {
            return Due::kNothing;
        }
        return count_ == 0 ? Due::kFull : Due::kRenew;
    }

    void sent(bool ok, int64_t now_us)
    {
        next_us_ = now_us + (ok ? kIntervalUs : kRetryUs);
        if (ok) {
            count_ = (count_ + 1) % kFullEvery;
        }
    }

private:
    int64_t next_us_ = 0;
    int count_ = 0;
};

}  // namespace gx
