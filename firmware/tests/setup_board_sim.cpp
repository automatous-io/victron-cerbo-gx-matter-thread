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

// setup_board_sim.cpp
//
// Stands in for the board in setup_page_test.mjs: the firmware's parser on
// stdin, the replies of main/gx_setup.cpp on stdout. Starts without settings.

#include <cstdio>
#include "../main/gx_setup.h"

static void show(const char *what, const gx::Settings &s)
{
    if (s.complete()) {
        std::printf("\x1b[0;32mI (1234) gx_setup: %s host=%s id=********%s\x1b[0m\r\n", what, s.host,
                    s.portal + 8);
    } else {
        std::printf("W (1234) gx_setup: %s none. Open setup.html in Chrome\r\n", what);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    gx::LineReader reader;
    gx::Settings settings;
    for (int c; (c = std::getchar()) != EOF;) {
        if (!reader.feed(static_cast<char>(c))) {
            continue;
        }
        switch (gx::parse_setup_line(reader.line(), &settings)) {
        case gx::SetupLine::kNotForUs:
            break;
        case gx::SetupLine::kShow:
            show("SETUP", settings);
            break;
        case gx::SetupLine::kSet:
            show("SAVED", settings);
            std::fprintf(stderr, "%s %s\n", settings.host, settings.portal);
            break;
        case gx::SetupLine::kUnpair:
            std::printf("W (1234) gx_setup: UNPAIR done. Restarting\r\n");
            std::fprintf(stderr, "unpaired\n");
            break;
        default:
            std::printf("E (1234) gx_setup: ERROR refused\r\n");
            break;
        }
    }
}
