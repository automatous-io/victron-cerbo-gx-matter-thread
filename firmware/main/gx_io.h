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

// gx_io.h
//
// Interface between the GX MQTT session and the Matter side. Safe to call from
// any task.

#pragma once

#include <cstdint>
#include "gx_details.h"

// Return false if the GX has not reported the value recently.
bool read_gx_power_mw(int64_t *out);
bool read_gx_voltage_mv(int64_t *out);
bool read_gx_soc_half_percent(int64_t *out);
bool read_gx_charged_mwh(int64_t *out);
bool read_gx_discharged_mwh(int64_t *out);
bool read_gx_solar_mw(int64_t *out);
bool read_gx_solar_yield_mwh(int64_t *out);
bool read_gx_ac_out_mw(int64_t *out);
bool read_gx_shore_mw(int64_t *out);
bool read_gx_solar_stage(int64_t *out);
bool read_gx_vebus_stage(int64_t *out);
bool read_gx_mode(int64_t *out);
bool read_gx_mode_adjustable(int64_t *out);
bool read_gx_relay(int relay, int64_t *out);
bool read_gx_relay_function(int relay, int64_t *out);
bool read_gx_details(gx::Source source, gx::Details *out);  // Does not expire.

// True if the GX is connected and has no such device. Solar charger and
// MultiPlus only.
bool gx_device_absent(gx::Source source);

// The only values written to the GX. Rules are in gx_control.h.
enum GxWritable { kGxMode, kGxRelay1, kGxRelay2, kGxWritableCount };

void queue_gx_write(GxWritable what, int value);
