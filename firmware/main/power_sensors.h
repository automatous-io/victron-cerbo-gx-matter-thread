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

// power_sensors.h
//
// Solar, Battery and Total use for Apple Home's Energy section. Read-only.

#pragma once

#include <esp_err.h>
#include <esp_matter.h>

// Creates Solar, Battery, Total use and the Battery Charge tile, in that order.
esp_err_t create_power_sensors(esp_matter::node_t *node);

// Add a power measurement to an outlet from power_controls.cpp.
esp_err_t create_inverter_sensor(esp_matter::endpoint_t *endpoint);
esp_err_t create_shore_sensor(esp_matter::endpoint_t *endpoint);
esp_err_t create_battery_source(esp_matter::endpoint_t *endpoint);

// Starts the 1 s update timer. Call after esp_matter::start().
esp_err_t start_power_reporting();
