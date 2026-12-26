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

// readings_test.cpp
//
// Host test for main/gx_readings.h and main/gx_keepalive.h.

#undef NDEBUG

#include <algorithm>
#include <cassert>
#include <cstdio>
#include <string>
#include "../main/gx_readings.h"
#include "../main/gx_control.h"
#include "../main/gx_keepalive.h"

static const char *kTopic = "N/test/battery/1/Dc/0/Power";

static gx::Frame frame(const std::string &topic, const std::string &data)
{
    const int n = static_cast<int>(data.size());
    return {topic.data(), static_cast<int>(topic.size()), data.data(), n, n, 0, false};
}

static bool parse(const std::string &data, int64_t *mw)
{
    const std::string topic = kTopic;
    return gx::parse_value(frame(topic, data), gx::kPowerRule, mw);
}

static void accepts(const std::string &data, int64_t want)
{
    int64_t mw = INT64_MIN;
    assert(parse(data, &mw));
    assert(mw == want);
}

static void rejects(const std::string &data)
{
    int64_t mw = 42;
    assert(!parse(data, &mw));
    assert(mw == 42);
}

int main()
{
    accepts(R"({"value":-32.5})", -32500);
    accepts(R"({"value":0})", 0);
    accepts(R"({ "value" : 12 } )", 12000);
    accepts(R"({"value":-32.99995})", -33000);
    accepts(R"({"value":-131.39999389648})", -131400);
    accepts(R"({"value":7500})", 7500000);
    accepts(R"({"value":-7500})", -7500000);

    rejects("");
    rejects(R"({"value":null})");
    rejects(R"({"value":"12"})");
    rejects(R"({"value":true})");
    rejects(R"({"value":[12]})");
    rejects(R"({"Value":12})");
    rejects(R"({})");
    rejects("12");
    rejects(R"({"value":12)");
    rejects(R"({"value":12}x)");
    rejects(R"({"value":7500.001})");
    rejects(R"({"value":1e999})");
    rejects(std::string("{\"value\":12}\0x", 14));
    rejects(R"({"value":1})" + std::string(gx::kMaxPayload, ' '));

    const std::string topic = kTopic, good = R"({"value":12})", other = topic + "X",
                      shorter = topic.substr(1);
    const gx::Rule &rule = gx::kPowerRule;
    int64_t mw = 0;
    assert(gx::parse_value(frame(topic, good), rule, &mw) && mw == 12000);
    assert(gx::topic_is(frame(topic, good), kTopic));
    assert(!gx::topic_is(frame(other, good), kTopic));
    assert(!gx::topic_is(frame(shorter, good), kTopic));
    gx::Frame f = frame(topic, good);
    f.topic = nullptr;
    assert(!gx::topic_is(f, kTopic));
    f = frame(topic, good);
    f.retain = true;
    assert(!gx::parse_value(f, rule, &mw));
    f = frame(topic, good);
    f.offset = 1;
    assert(!gx::parse_value(f, rule, &mw));
    f = frame(topic, good);
    f.total_len += 1;
    assert(!gx::parse_value(f, rule, &mw));
    f = frame(topic, good);
    f.data = nullptr;
    assert(!gx::parse_value(f, rule, &mw));
    f = frame(topic, good);
    f.data_len = -1;
    assert(!gx::parse_value(f, rule, &mw));

    // Voltage in mV, level in half percent.
    const auto value = [&](const char *json, const gx::Rule &r, int64_t want) {
        const std::string d = json;
        int64_t v = -1;
        assert(gx::parse_value(frame(topic, d), r, &v));
        assert(v == want);
    };
    const auto refuse = [&](const char *json, const gx::Rule &r) {
        const std::string d = json;
        int64_t v = 0;
        assert(!gx::parse_value(frame(topic, d), r, &v));
    };
    value(R"({"value":13.529999732971191})", gx::kVoltageRule, 13530);
    value(R"({"value":0})", gx::kVoltageRule, 0);
    refuse(R"({"value":-0.1})", gx::kVoltageRule);
    refuse(R"({"value":20.01})", gx::kVoltageRule);
    refuse(R"({"value":null})", gx::kVoltageRule);
    value(R"({"value":88.5})", gx::kSocRule, 177);
    value(R"({"value":100})", gx::kSocRule, 200);
    value(R"({"value":0})", gx::kSocRule, 0);
    refuse(R"({"value":100.1})", gx::kSocRule);
    refuse(R"({"value":-1})", gx::kSocRule);
    refuse(R"({"value":null})", gx::kSocRule);

    // Solar in mW, never negative. 0 W overnight is a valid reading.
    value(R"({"value":192})", gx::kSolarRule, 192000);
    value(R"({"value":0})", gx::kSolarRule, 0);
    value(R"({"value":3000})", gx::kSolarRule, 3000000);
    refuse(R"({"value":-1})", gx::kSolarRule);
    refuse(R"({"value":3000.1})", gx::kSolarRule);
    refuse(R"({"value":null})", gx::kSolarRule);
    assert(gx::kSolarRule.ttl_us > 180'000'000);

    // Lifetime counters: 0.01 kWh is 10,000 mWh.
    value(R"({"value":0.01})", gx::kEnergyRule, 10000);
    value(R"({"value":1234.5600000000001})", gx::kEnergyRule, 1234560000);
    value(R"({"value":1000000})", gx::kEnergyRule, 1000000000000);
    refuse(R"({"value":-0.01})", gx::kEnergyRule);
    refuse(R"({"value":1000001})", gx::kEnergyRule);
    refuse(R"({"value":null})", gx::kEnergyRule);

    assert(gx::charge_level(false, 0) == 0);
    assert(gx::charge_level(true, 177) == 0 && gx::charge_level(true, 41) == 0);
    assert(gx::charge_level(true, 40) == 1 && gx::charge_level(true, 21) == 1);
    assert(gx::charge_level(true, 20) == 2 && gx::charge_level(true, 0) == 2);

    // value -> change -> null -> recovery -> expiry -> clock rollback
    const int64_t ttl = gx::kPowerRule.ttl_us;
    gx::Sample s;
    int64_t out = 7;
    assert(!s.read(0, ttl, &out) && out == 7);
    s.set(-32000, 0);
    assert(s.read(0, ttl, &out) && out == -32000);
    s.set(-33000, 1000);
    assert(s.read(1000, ttl, &out) && out == -33000);
    s.clear();
    assert(!s.read(1000, ttl, &out));
    s.set(5000, 2000);
    assert(s.read(2000 + ttl, ttl, &out) && out == 5000);
    assert(!s.read(2001 + ttl, ttl, &out));
    assert(s.read(2001 + ttl, ttl + 1, &out));
    // Everything must outlast the 3-minute full refresh.
    for (const gx::Rule &r :
         {gx::kPowerRule, gx::kVoltageRule, gx::kSocRule, gx::kSolarRule, gx::kAcRule, gx::kEnergyRule}) {
        assert(r.ttl_us > 2 * 180'000'000);
    }
    assert(!s.read(1999, ttl, &out));
    assert(!s.read(2000, ttl, nullptr));

    // Every whole percent reads back unchanged, rounded or truncated.
    for (int percent = 0; percent <= 100; ++percent) {
        const int level = gx::percent_as_level(percent * 2);
        assert(level >= 1 && level <= 254);
        assert(level * 100 / 254 == percent && std::lround(level * 100 / 254.0) == percent);
        if (percent > 0) {
            assert(gx::percent_as_level(percent * 2 - 1) == level);  // Half percents round up.
        }
    }
    assert(gx::percent_as_level(-1) == 1 && gx::percent_as_level(201) == 254);

    // Charging: from 10 W, until below 5 W, each held for 10 s.
    const int64_t sec = 1'000'000;
    using gx::Charging;
    gx::ChargeDetector charge;
    const auto battery = [&](int64_t mw, int64_t at) { return charge.update(true, mw, 90000, 0, 0, false, at); };
    assert(charge.update(false, 90000, 90000, 0, 0, false, 0) == Charging::kUnknown);
    assert(battery(90000, 1 * sec) == Charging::kSolar);  // The first reading counts at once.
    assert(battery(5000, 2 * sec) == Charging::kSolar);
    assert(battery(-40000, 3 * sec) == Charging::kSolar);  // Short load.
    assert(battery(-40000, 12 * sec) == Charging::kSolar);
    assert(battery(90000, 13 * sec) == Charging::kSolar);
    assert(battery(4999, 14 * sec) == Charging::kSolar);
    assert(battery(-40000, 24 * sec - 1) == Charging::kSolar);
    assert(battery(-40000, 24 * sec) == Charging::kNo);
    assert(battery(9999, 25 * sec) == Charging::kNo && battery(9999, 60 * sec) == Charging::kNo);
    assert(battery(10000, 61 * sec) == Charging::kNo && battery(10000, 71 * sec - 1) == Charging::kNo);
    assert(battery(10000, 71 * sec) == Charging::kSolar);
    assert(charge.update(false, 0, 0, 0, 0, false, 72 * sec) == Charging::kUnknown);  // Lost connection.
    assert(battery(7000, 73 * sec) == Charging::kNo);  // Starts over: needs 10 W again.
    assert(battery(90000, 74 * sec) == Charging::kNo && battery(90000, 84 * sec) == Charging::kSolar);

    // Shore or solar. In watts, from a fresh start.
    const auto source = [&](int64_t mw, int64_t solar, int64_t shore, int64_t ac_out) {
        gx::ChargeDetector fresh;
        return fresh.update(true, mw * 1000, solar * 1000, shore * 1000, ac_out * 1000, false, 0);
    };
    assert(source(922, 12, 1222, -26) == Charging::kShore);  // Seen on the test system.
    assert(source(-17, 10, 0, 0) == Charging::kNo);          // Same.
    assert(source(100, 200, 0, 60) == Charging::kSolar);
    assert(source(150, 200, 520, 500) == Charging::kSolar);   // Shore only feeds the AC loads.
    assert(source(300, 0, 0, 0) == Charging::kSolar);         // Alternator.
    gx::ChargeDetector plugged;
    assert(plugged.update(true, 100000, 200000, 0, 0, false, 0) == Charging::kSolar);
    assert(plugged.update(true, 900000, 200000, 1200000, 0, false, 1 * sec) == Charging::kSolar);
    assert(plugged.update(true, 900000, 200000, 1200000, 0, false, 11 * sec) == Charging::kShore);
    assert(plugged.update(true, 100000, 200000, 0, 0, false, 12 * sec) == Charging::kShore);
    assert(plugged.update(true, 100000, 200000, 0, 0, false, 22 * sec) == Charging::kSolar);
    gx::ChargeDetector evening;  // Unplugged at night: both change together.
    assert(evening.update(true, 900000, 0, 1200000, 0, false, 0) == Charging::kShore);
    assert(evening.update(true, -50000, 0, 0, 0, false, 1 * sec) == Charging::kShore);
    assert(evening.update(true, -50000, 0, 0, 0, false, 11 * sec) == Charging::kNo);

    // Full: a charger in float or storage, and the battery at rest.
    assert(gx::charger_done(true, 5) && gx::charger_done(true, 6));
    assert(!gx::charger_done(false, 5) && !gx::charger_done(true, 3) && !gx::charger_done(true, 4));
    gx::ChargeDetector full;
    const auto resting = [&](int64_t mw, bool done, int64_t at) {
        return full.update(true, mw, 0, 1200000, 0, done, at);
    };
    assert(resting(900000, false, 0) == Charging::kShore);
    assert(resting(3000, true, 1 * sec) == Charging::kShore);
    assert(resting(3000, true, 11 * sec) == Charging::kFull);
    assert(resting(-9999, true, 30 * sec) == Charging::kFull);
    assert(resting(-10000, true, 31 * sec) == Charging::kFull);  // A load, charger still in float.
    assert(resting(-10000, true, 41 * sec) == Charging::kNo);
    assert(resting(0, true, 42 * sec) == Charging::kNo && resting(0, true, 52 * sec) == Charging::kFull);
    assert(resting(50000, true, 53 * sec) == Charging::kFull);  // Topping up.
    assert(resting(50000, true, 63 * sec) == Charging::kShore);
    assert(full.update(false, 0, 0, 0, 0, true, 64 * sec) == Charging::kUnknown);

    // 173 W solar, no shore power, 89.166 W into the battery.
    int64_t part = 5;
    assert(gx::value_or_absent(true, false, &part) && part == 5);
    assert(!gx::value_or_absent(false, false, &part));  // Unknown is not 0.
    assert(gx::value_or_absent(false, true, &part) && part == 0);
    assert(gx::total_use_mw(173000, 0, 89166) == 83834);
    assert(gx::total_use_mw(0, 0, -60000) == 60000);        // Night, battery only.
    assert(gx::total_use_mw(0, 900000, 600000) == 300000);  // Shore power: charging and loads.
    assert(gx::total_use_mw(50000, 0, 80000) == 0);         // Readings out of step.

    gx::EnergyMeter meter;
    meter.restore(1000);
    const int64_t s1 = 1'000'000;
    for (int64_t t = 0; t <= 3600; ++t) {
        meter.add(true, 84000, t * s1);
    }
    assert(meter.mwh() == 1000 + 84000);  // 84 W for an hour.
    meter.add(false, 0, 3601 * s1);       // Unknown in between: not counted.
    meter.add(true, 84000, 3602 * s1);
    assert(meter.mwh() == 85000);
    meter.add(true, 84000, 3700 * s1);  // Gap too long.
    meter.add(true, 84000, 3699 * s1);  // Clock going backwards.
    assert(meter.mwh() == 85000);
    gx::EnergyMeter slow;  // Small loads add up.
    for (int64_t t = 0; t <= 3600; ++t) {
        slow.add(true, 1, t * s1);
    }
    assert(slow.mwh() == 1);

    // Full request first, then within the GX's 60 s limit. Every reading can
    // miss one full refresh without expiring.
    using Due = gx::KeepAlive::Due;
    gx::KeepAlive keepalive;
    const int64_t begin = 5 * s1, tick = s1 / 10;
    int64_t last_any = begin, last_full = begin, longest_any = 0, longest_full = 0;
    int full_count = 0, renew_count = 0;
    assert(keepalive.due(begin) == Due::kFull);
    for (int64_t t = begin; t < begin + 3600 * s1; t += tick) {
        const Due due = keepalive.due(t);
        if (due == Due::kNothing) {
            continue;
        }
        longest_any = std::max(longest_any, t - last_any);
        last_any = t;
        if (due == Due::kFull) {
            longest_full = std::max(longest_full, t - last_full);
            last_full = t;
            ++full_count;
        } else {
            ++renew_count;
        }
        keepalive.sent(true, t);
        assert(keepalive.due(t) == Due::kNothing);
    }
    assert(full_count == 20 && renew_count == 100);
    assert(longest_any == 30 * s1 && longest_full == 180 * s1);
    for (const gx::Rule &r : {gx::kPowerRule, gx::kVoltageRule, gx::kSocRule, gx::kSolarRule, gx::kAcRule,
                              gx::kEnergyRule, gx::kModeRule, gx::kFlagRule, gx::kRelayFunctionRule}) {
        assert(r.ttl_us > 2 * longest_full);
    }
    // Failed requests are retried early. A failed full request stays full.
    gx::KeepAlive failing;
    failing.sent(false, begin);
    assert(failing.due(begin + 5 * s1 - 1) == Due::kNothing && failing.due(begin + 5 * s1) == Due::kFull);
    failing.sent(true, begin + 5 * s1);
    assert(failing.due(begin + 35 * s1) == Due::kRenew);
    failing.sent(false, begin + 35 * s1);
    assert(failing.due(begin + 40 * s1) == Due::kRenew);

    std::puts("readings_test: all passed");
}
