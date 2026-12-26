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

// gx_setup.h
//
// Cerbo address and VRM ID, and the commands that set them over USB.

#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string_view>

namespace gx {

struct Settings {
    char host[16] = {};    // Dotted IPv4.
    char portal[13] = {};  // 12 hex digits, lower case.

    bool complete() const { return host[0] && portal[0]; }

    bool operator==(const Settings &o) const
    {
        return std::strcmp(host, o.host) == 0 && std::strcmp(portal, o.portal) == 0;
    }
};

inline bool parse_host(std::string_view text, char (&out)[16])
{
    int part[4] = {}, index = 0, digits = 0;
    for (char c : text) {
        if (c == '.') {
            if (digits == 0 || ++index > 3) {
                return false;
            }
            digits = 0;
        } else if (c >= '0' && c <= '9') {
            if (digits > 0 && part[index] == 0) {
                return false;  // Leading zero: some parsers read octal.
            }
            part[index] = part[index] * 10 + (c - '0');
            if (++digits > 3 || part[index] > 255) {
                return false;
            }
        } else {
            return false;
        }
    }
    if (index != 3 || digits == 0 || part[0] == 0 || part[0] == 127 || part[0] > 223) {
        return false;
    }
    const uint8_t a = part[0], b = part[1], c = part[2], d = part[3];  // Max 255, always fits.
    std::snprintf(out, sizeof(out), "%d.%d.%d.%d", a, b, c, d);
    return true;
}

inline bool parse_portal(std::string_view text, char (&out)[13])
{
    if (text.size() != 12) {
        return false;
    }
    char id[13] = {};
    for (size_t i = 0; i < 12; ++i) {
        char c = text[i];
        if (c >= 'A' && c <= 'F') {
            c = static_cast<char>(c - 'A' + 'a');
        }
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) {
            return false;
        }
        id[i] = c;
    }
    std::memcpy(out, id, sizeof(id));
    return true;
}

enum class SetupLine { kNotForUs, kShow, kSet, kUnpair, kBadHost, kBadId, kIncomplete, kUnknownWord };

// gx-setup                       prints the settings
// gx-setup host=<IPv4> id=<ID>   saves them. One is enough once both are set
// gx-setup unpair                resets the pairing
// `settings` changes only on kSet.
inline SetupLine parse_setup_line(std::string_view line, Settings *settings)
{
    const auto next_word = [&line] {
        while (!line.empty() && line.front() == ' ') {
            line.remove_prefix(1);
        }
        const std::string_view word = line.substr(0, line.find(' '));
        line.remove_prefix(word.size());
        return word;
    };
    if (next_word() != "gx-setup") {
        return SetupLine::kNotForUs;
    }
    if (line == " unpair") {
        return SetupLine::kUnpair;  // Exact match only.
    }
    Settings changed = *settings;
    int words = 0;
    for (std::string_view word = next_word(); !word.empty(); word = next_word(), ++words) {
        if (word.substr(0, 5) == "host=") {
            if (!parse_host(word.substr(5), changed.host)) {
                return SetupLine::kBadHost;
            }
        } else if (word.substr(0, 3) == "id=") {
            if (!parse_portal(word.substr(3), changed.portal)) {
                return SetupLine::kBadId;
            }
        } else {
            return SetupLine::kUnknownWord;
        }
    }
    if (words == 0) {
        return SetupLine::kShow;
    }
    if (!changed.complete()) {
        return SetupLine::kIncomplete;
    }
    *settings = changed;
    return SetupLine::kSet;
}

// Assembles lines. Overlong ones are dropped.
class LineReader {
public:
    bool feed(char c)
    {
        if (c == '\n' || c == '\r') {
            if (size_ == 0) {
                return false;  // Second half of "\r\n": keep the line.
            }
            const bool ok = !overflow_;
            buffer_[size_] = '\0';
            size_ = 0;
            overflow_ = false;
            return ok;
        }
        if (c < 32 || c > 126) {
            return false;
        }
        if (size_ + 1 < sizeof(buffer_)) {
            buffer_[size_++] = c;
        } else {
            overflow_ = true;
        }
        return false;
    }

    const char *line() const { return buffer_; }  // Valid after feed() returned true, until the next feed().

private:
    char buffer_[96] = {};
    size_t size_ = 0;
    bool overflow_ = false;
};

}  // namespace gx

// Implemented in gx_setup.cpp. Safe to call from any task.
void start_gx_setup();                        // Loads the saved settings and starts listening on USB.
uint32_t get_gx_settings(gx::Settings *out);  // Returns the settings version.
bool gx_settings_changed(uint32_t version);   // True after a newer save.
