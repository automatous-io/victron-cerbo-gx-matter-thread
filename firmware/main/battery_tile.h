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

// battery_tile.h
//
// Battery Charge tile: a color light with the battery percentage as its
// brightness, and a color for charging from solar, from shore power, or not.

#pragma once

#include <esp_err.h>
#include <esp_matter.h>

esp_err_t create_battery_tile(esp_matter::node_t *node);

// Updates the tile from the GX. Call once a second on the Matter thread.
void sync_battery_tile();
