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

// setup_test.cpp
//
// Host test for main/gx_setup.h and main/gx_discovery.h. Addresses and VRM IDs
// are made up.

#undef NDEBUG

#include <cassert>
#include <cstdio>
#include <string>
#include "../main/gx_discovery.h"
#include "../main/gx_setup.h"

using namespace gx;

static const char *kId = "0123456789ab";

static SetupLine setup(const std::string &line, Settings *s)
{
    return parse_setup_line(line, s);
}

static bool host_ok(const std::string &text, const std::string &want = "")
{
    char out[16] = "unchanged";
    const bool ok = parse_host(text, out);
    assert(std::string(out) == (ok ? (want.empty() ? text : want) : "unchanged"));
    return ok;
}

static Finding find(const std::string &topic, const std::string &data, bool retain = false)
{
    const int n = static_cast<int>(data.size());
    return parse_finding({topic.data(), static_cast<int>(topic.size()), data.data(), n, n, 0, retain}, kId);
}

static std::string n(const std::string &path)
{
    return std::string("N/") + kId + "/" + path;
}

int main()
{
    assert(host_ok("192.168.1.20") && host_ok("10.0.0.5") && host_ok("172.16.255.254") && host_ok("1.0.0.0"));
    for (const char *bad : {"", "192.168.1", "192.168.1.", ".192.168.1.1", "192.168.1.256", "192.168.1.1.1",
                            "192..1.1", "192.168.1.01", "192.168.1.1000", "0.0.0.0", "127.0.0.1", "224.0.0.1",
                            "255.255.255.255", "venus.local", "192.168.1.1 ", "-1.2.3.4", "1.2.3.4:1883"}) {
        assert(!host_ok(bad));
    }

    Settings s;
    assert(!s.complete());
    assert(setup("", &s) == SetupLine::kNotForUs && setup("hello", &s) == SetupLine::kNotForUs &&
           setup("gx-setupx host=1.2.3.4", &s) == SetupLine::kNotForUs);
    assert(setup("gx-setup", &s) == SetupLine::kShow && setup("  gx-setup  ", &s) == SetupLine::kShow);
    assert(setup("gx-setup host=192.168.1.20", &s) == SetupLine::kIncomplete && !s.host[0]);
    assert(setup("gx-setup host=192.168.1.20 id=0123456789", &s) == SetupLine::kBadId && !s.host[0]);
    assert(setup("gx-setup host=192.168.1.20 id=0123456789abc", &s) == SetupLine::kBadId);
    assert(setup("gx-setup host=192.168.1.20 id=0123456789ag", &s) == SetupLine::kBadId);
    assert(setup("gx-setup host=192.168.1.20 id=", &s) == SetupLine::kBadId);
    assert(setup("gx-setup host=192.168.1 id=0123456789ab", &s) == SetupLine::kBadHost);
    assert(setup("gx-setup host= id=0123456789ab", &s) == SetupLine::kBadHost);
    assert(setup("gx-setup hots=192.168.1.20 id=0123456789ab", &s) == SetupLine::kUnknownWord &&
           !s.complete());
    assert(setup("gx-setup host=192.168.1.20  id=0123456789AB", &s) == SetupLine::kSet && s.complete());
    assert(std::string(s.host) == "192.168.1.20" && std::string(s.portal) == kId);
    // One value can be changed alone once both are set. Errors change nothing.
    const Settings before = s;
    assert(setup("gx-setup host=10.0.0.5 id=nope", &s) == SetupLine::kBadId && s == before);
    assert(setup("gx-setup host=10.0.0.5", &s) == SetupLine::kSet && std::string(s.host) == "10.0.0.5" &&
           std::string(s.portal) == kId);
    assert(!(s == before));

    // unpair: exact match only, settings stay.
    const Settings kept = s;
    assert(setup("gx-setup unpair", &s) == SetupLine::kUnpair && s == kept);
    for (const char *no : {"gx-setup unpair now", "gx-setup unpai", "gx-setup unpaired",
                           "gx-setup host=1.2.3.4 unpair", "gx-setup UNPAIR"}) {
        assert(setup(no, &s) == SetupLine::kUnknownWord && s == kept);
    }
    assert(setup("unpair", &s) == SetupLine::kNotForUs);

    LineReader reader;
    const auto type = [&](const std::string &text) {
        int lines = 0;
        for (char c : text) {
            lines += reader.feed(c);
        }
        return lines;
    };
    assert(type("\r\n\n") == 0);
    assert(type("gx-set") == 0 && type("up\r") == 1 && std::string(reader.line()) == "gx-setup");
    assert(type("\n") == 0);
    assert(type(std::string("a\x01\x1b\xc3") + "b\n") == 1 && std::string(reader.line()) == "ab");
    assert(type(std::string(500, 'x') + "\n") == 0);  // Overlong line dropped.
    assert(type("gx-setup host=192.168.100.200 id=0123456789ab\r\n") == 1 &&
           setup(reader.line(), &s) == SetupLine::kSet);
    assert(type(std::string(95, 'y') + "\n") == 1 && type(std::string(96, 'y') + "\n") == 0);

    // Device topics.
    Finding f = find(n("battery/277/ProductId"), R"({"value":41859})");
    assert(f.kind == Finding::kBattery && f.number == 277);
    f = find(n("solarcharger/0/ProductId"), R"({"value":0})");
    assert(f.kind == Finding::kSolar && f.number == 0);
    f = find(n("vebus/276/ProductId"), R"({"value":9760})");
    assert(f.kind == Finding::kVebus && f.number == 276);
    assert(find(n("vebus/276/ProductId"), R"({"value":null})").kind ==
           Finding::kNothing);  // No device.
    assert(find(n("vebus/276/ProductId"), R"({"value":9760})", true).kind == Finding::kNothing);
    assert(find(n("system/0/VebusInstance"), R"({"value":276})").number == 276);
    assert(find(n("system/0/VebusInstance"), R"({"value":null})").kind == Finding::kNothing);
    f = find(n("system/0/ActiveBatteryService"), R"({"value":"com.victronenergy.battery/277"})");
    assert(f.kind == Finding::kActiveBattery && f.number == 277);
    f = find(n("system/0/ActiveBatteryService"), R"({"value":"com.victronenergy.vebus/276"})");
    assert(f.kind == Finding::kActiveBattery && f.number == -1);
    assert(find(n("system/0/ActiveBatteryService"), R"({"value":null})").kind == Finding::kNothing);
    assert(find(n("system/0/ActiveBatteryService"), R"({"value":)").kind == Finding::kNothing);
    assert(find(n("full_publish_completed"), R"({"value":1702459522})").kind == Finding::kComplete);
    for (const std::string &topic :
         {n("battery/277/Dc/0/Power"), n("battery/277/ProductIdX"), n("battery//ProductId"),
          n("battery/x/ProductId"), n("battery/277/2/ProductId"), n("tank/20/ProductId"),
          n("battery/1234567890/ProductId"), std::string("N/ffffffffffff/battery/277/ProductId"),
          std::string("W/") + kId + "/battery/277/ProductId", std::string("N/"), std::string()}) {
        assert(find(topic, R"({"value":1})").kind == Finding::kNotDiscovery);
    }

    // One of each, in any order, before and after the GX's selection.
    Finder one;
    assert(!one.heard() && !one.complete() && one.devices() == Devices{});
    one.apply(find(n("solarcharger/279/ProductId"), R"({"value":41050})"));
    assert(one.heard() && one.devices().solar == 279 && one.devices().battery == -1);
    one.apply(find(n("battery/277/ProductId"), R"({"value":41859})"));
    one.apply(find(n("vebus/276/ProductId"), R"({"value":9760})"));
    const Devices found = one.devices();
    assert(found.battery == 277 && found.solar == 279 && found.vebus == 276);
    one.apply(find(n("system/0/ActiveBatteryService"), R"({"value":"com.victronenergy.battery/277"})"));
    one.apply(find(n("system/0/VebusInstance"), R"({"value":276})"));
    one.apply(find(n("battery/277/ProductId"), R"({"value":41859})"));
    one.apply(find(n("system/0/VebusInstance"), R"({"value":null})"));
    one.apply(find(n("full_publish_completed"), R"({"value":1702459522})"));
    assert(one.devices() == found && one.complete() && one.batteries() == 1);
    assert(!one.no_solar() && !one.no_vebus());

    // Several of each: the GX's selection, or none.
    Finder many;
    for (const char *path :
         {"battery/512/ProductId", "battery/277/ProductId", "vebus/276/ProductId", "vebus/261/ProductId",
          "solarcharger/289/ProductId", "solarcharger/279/ProductId"}) {
        many.apply(find(n(path), R"({"value":1})"));
    }
    assert(many.devices().battery == -1 && many.devices().vebus == -1 && many.devices().solar == 279 &&
           many.solars() == 2);
    many.apply(find(n("system/0/ActiveBatteryService"), R"({"value":"com.victronenergy.battery/512"})"));
    many.apply(find(n("system/0/VebusInstance"), R"({"value":276})"));
    assert(many.devices().battery == 512 && many.devices().vebus == 276);
    // Another battery monitor selected. The difference restarts the session.
    const Devices old = many.devices();
    many.apply(find(n("system/0/ActiveBatteryService"), R"({"value":"com.victronenergy.battery/277"})"));
    assert(many.devices() != old && many.devices().battery == 277);

    // Several without a selection are not absent.
    Finder unselected;
    unselected.apply(find(n("vebus/276/ProductId"), R"({"value":1})"));
    unselected.apply(find(n("vebus/261/ProductId"), R"({"value":1})"));
    unselected.apply(find(n("full_publish_completed"), R"({"value":1})"));
    assert(unselected.devices().vebus == -1 && !unselected.no_vebus() && unselected.no_solar());

    // An empty answer still counts. Devices over the limit are ignored.
    Finder none;
    assert(!none.no_solar() && !none.no_vebus());  // Not known yet.
    none.apply(find(n("full_publish_completed"), R"({"value":1})"));
    assert(none.heard() && none.complete() && none.devices() == Devices{});
    assert(none.no_solar() && none.no_vebus());
    for (int i = 20; i > 0; --i) {
        none.apply({Finding::kSolar, i});
    }
    assert(none.solars() == 8 && none.devices().solar == 13 && !none.no_solar());

    std::puts("setup_test: all passed");
}
