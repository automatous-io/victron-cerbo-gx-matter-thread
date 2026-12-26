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

// matter_bridge.h
//
// Matter bridge with each Victron device and reading as a bridged device. Apple Home (iOS 27)
// lists sensors without a button under Energy in this setup.

#pragma once

#include <esp_err.h>
#include <esp_matter.h>
#include "gx_details.h"

// Creates the bridge endpoint. Call once, before make_bridged().
esp_err_t create_bridge(esp_matter::node_t *node);

// Turns a finished endpoint into a bridged device. Call last: Bridged Node goes
// last in the device type list, as in the Homebridge plugins. `name` is the
// tile name. `source` is the device behind it, kNone for the bridge itself.
// `product` is shown until the GX reports the model. Max 32 characters each.
esp_err_t make_bridged(esp_matter::endpoint_t *endpoint, const char *name, const char *product,
                       gx::Source source);

// Reports model, serial number and firmware version of the Victron devices to
// Home on change, and saves them. Call regularly on the Matter thread.
void sync_bridge_details();

// Clears the pairing and Thread data and restarts, ready to pair. Keeps the
// Cerbo settings, Total use energy and device details, because Home holds on to
// the details it gets while pairing. Safe to call from any task.
esp_err_t reset_pairing();
