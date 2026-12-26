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

// antenna.h
//
// Antenna selection for the XIAO ESP32-C6.
//
// The module has an RF switch controlled by GPIO3 and GPIO14 that routes the
// radio between the built-in ceramic antenna and the external U.FL connector.
// ESP-IDF does not set it up for this board. This file selects the built-in
// antenna, and must run before any radio starts.

#pragma once

#include <esp_err.h>

esp_err_t antenna_init();
