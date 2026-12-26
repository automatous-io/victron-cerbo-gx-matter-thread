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

// board_info.h
//
// Maker, model, serial number and hardware version of the bridge itself. The
// firmware version is PROJECT_VER and PROJECT_VER_NUMBER in the top-level
// CMakeLists.txt.

#pragma once

#include <esp_err.h>
#include <esp_matter.h>

// Max 32 characters each.
constexpr char kBoardMaker[] = "AUTOMATOUS.IO";
constexpr char kBoardModel[] = "Matter Bridge for Cerbo GX";
constexpr char kBoardHardware[] = "Seeed XIAO ESP32-C6";  // Max 64 characters.

const char *board_serial();                          // Derived from the MAC address.
esp_err_t set_board_info(esp_matter::node_t *node);  // Call before esp_matter::start().
