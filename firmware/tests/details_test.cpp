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

// details_test.cpp
//
// Host test for main/gx_details.h. Serial numbers are made up.

#undef NDEBUG

#include <cassert>
#include <cstdio>
#include <string>
#include "../main/gx_details.h"

using namespace gx;

static const DetailPath &path(Source source, Detail detail)
{
    for (const auto &p : kDetailPaths) {
        if (p.source == source && p.detail == detail) {
            return p;
        }
    }
    assert(false);
}

static bool take(Details *d, Source source, Detail detail, const std::string &data, bool retain = false,
                 int total = -1, int offset = 0)
{
    const int n = static_cast<int>(data.size());
    return parse_detail({"t", 1, data.data(), n, total < 0 ? n : total, offset, retain}, path(source, detail),
                        d);
}

static std::string firmware(Source source, const std::string &value)
{
    Details d;
    return take(&d, source, Detail::kFirmware, "{\"value\":" + value + "}")
               ? d.firmware
               : (assert(!d.firmware[0]), "none");
}

static std::string model(const std::string &name)
{
    Details d;
    return take(&d, Source::kVebus, Detail::kModel, "{\"value\":\"" + name + "\"}")
               ? d.model
               : (assert(!d.model[0]), "none");
}

int main()
{
    // All three details, once per device.
    assert(kDetailCount == 3 * kSourceCount);
    for (int s = 0; s < kSourceCount; ++s) {
        for (Detail d : {Detail::kModel, Detail::kSerial, Detail::kFirmware}) {
            path(static_cast<Source>(s), d);
        }
    }

    // Values from a Cerbo-S GX.
    assert(firmware(Source::kBattery, "1049") == "v4.19" && firmware(Source::kSolar, "360") == "v1.68");
    assert(firmware(Source::kVebus, "1072") == "430" && firmware(Source::kGx, "\"v3.86\"") == "v3.86");
    assert(model("BMV-712 Smart") == "BMV-712 Smart" &&
           model("SmartSolar Charger MPPT 150/35") == "SmartSolar Charger MPPT 150/35");
    assert(model("MultiPlus Compact 12/2000/80-50 120V") ==
           "MultiPlus Compact 12/2000/80-50");  // 36 characters, max 32.

    // Beta versions, letters and garbage give no version.
    assert(firmware(Source::kSolar, "78847") == "v1.33" && firmware(Source::kSolar, "78592") == "none");
    for (const char *bad : {"0", "-1", "1.5", "26", "16777216", "1e300", "null", "true", "[]", "\"\"",
                            "\"  \"", "\"12345678901234567\""}) {
        assert(firmware(Source::kSolar, bad) == "none");
    }
    assert(firmware(Source::kVebus, "78847") == "none" && firmware(Source::kSolar, "5") == "v0.05");

    // Length limits, word boundaries, non-printable characters.
    const std::string w32(32, 'x'), w33(33, 'x');
    assert(model(w32) == w32 && model(w33) == "none" && model(w32 + " y") == w32 &&
           model("a " + w32) == "a" && model("  a  ") == "a");
    for (const char *bad : {"", " ", "a\\nb", "caf\xc3\xa9", "a\\u0000"}) {
        assert(model(bad) == (std::string(bad) == "a\\u0000" ? "a" : "none"));
    }
    Details d;
    assert(take(&d, Source::kBattery, Detail::kSerial, "{\"value\":\"HQ0000TEST1\"}") &&
           std::string(d.serial) == "HQ0000TEST1");
    assert(!take(&d, Source::kBattery, Detail::kSerial, "{\"value\":\"" + w32 + " y\"}") &&
           std::string(d.serial) == "HQ0000TEST1");  // Never cut.
    assert(!take(&d, Source::kBattery, Detail::kSerial, "{\"value\":123}") &&
           !take(&d, Source::kBattery, Detail::kModel, "{\"value\":null}"));

    // Incomplete, retained or broken messages change nothing.
    const std::string good = "{\"value\":\"New\"}";
    const Details before = d;
    assert(!take(&d, Source::kBattery, Detail::kSerial, good, true) &&
           !take(&d, Source::kBattery, Detail::kSerial, good, false, 99) &&
           !take(&d, Source::kBattery, Detail::kSerial, good, false, -1, 4));
    assert(!take(&d, Source::kBattery, Detail::kSerial, "{\"value\":\"Ne") &&
           !take(&d, Source::kBattery, Detail::kSerial, "") &&
           !take(&d, Source::kBattery, Detail::kSerial, "{\"value\":\"" + std::string(200, 'x') + "\"}"));
    assert(d == before && d != Details{});
    std::puts("details_test: all passed");
}
