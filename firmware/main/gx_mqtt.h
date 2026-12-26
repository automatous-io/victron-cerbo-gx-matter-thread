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

// gx_mqtt.h
//
// One MQTT session with the GX.

#pragma once

#include <cstdint>
#include "gx_setup.h"
#include "lwip/sockets.h"

// Blocks until the session ends, then frees the client. Retry is up to the
// caller.
void run_gx_session(const in6_addr &addr, const gx::Settings &settings, uint32_t settings_version);
