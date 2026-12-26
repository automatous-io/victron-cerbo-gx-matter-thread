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

// control_test.cpp
//
// Host test for main/gx_control.h.

#undef NDEBUG

#include <cassert>
#include <cstdio>
#include <string>
#include "../main/gx_control.h"

using namespace gx;

static bool parses(const std::string &data, const Rule &rule, int64_t want)
{
    const std::string topic = "t";
    const int n = static_cast<int>(data.size());
    int64_t v = -99;
    return parse_value({topic.data(), 1, data.data(), n, n, 0, false}, rule, &v) && v == want;
}

int main()
{
    // All four modes, both ways.
    for (int64_t m = 1; m <= 4; ++m) {
        assert(mode_for(inverter_on(m), charger_on(m)) == m);
    }
    assert(mode_for(true, true) == 3 && mode_for(true, false) == 2 && mode_for(false, true) == 1 &&
           mode_for(false, false) == 4);

    // Inverter: Off or On. Charger: the charger half only.
    assert(inverter_target(3, false) == 4 && inverter_target(2, false) == 4 &&
           inverter_target(4, true) == 3 && inverter_target(1, true) == 3);
    assert(inverter_target(3, true) == 3 && inverter_target(2, true) == 2 && inverter_target(4, false) == 4 &&
           inverter_target(1, false) == 1);
    assert(charger_target(3, false) == 2 && charger_target(2, true) == 3 && charger_target(1, false) == 4 &&
           charger_target(4, true) == 1);
    // The order of the two switches does not matter.
    assert(charger_target(inverter_target(3, false), false) == 4 &&
           inverter_target(charger_target(3, false), false) == 4);
    assert(charger_target(inverter_target(4, true), true) == 3 &&
           inverter_target(charger_target(4, true), true) == 3);

    assert(parses(R"({"value":3})", kModeRule, 3));
    assert(!parses(R"({"value":0})", kModeRule, 0));
    assert(!parses(R"({"value":5})", kModeRule, 5));
    assert(!parses(R"({"value":null})", kModeRule, 0));
    assert(parses(R"({"value":1})", kFlagRule, 1));
    assert(!parses(R"({"value":2})", kFlagRule, 2));
    assert(parses(R"({"value":-1})", kRelayFunctionRule, -1));

    // No writes before the first report or after the GX goes quiet.
    int64_t v = 0;
    Setpoint s;
    assert(!s.effective(&v));
    assert(decide(s, true, kModeOff) == Verdict::kUnavailable);
    s.update(true, kModeOn, 0);
    assert(s.effective(&v) && v == kModeOn);
    assert(decide(s, true, kModeOn) == Verdict::kNoChange);
    assert(decide(s, true, kModeOff) == Verdict::kWrite);
    assert(decide(s, false, kModeOff) == Verdict::kLocked);
    s.update(false, 0, 1);
    assert(decide(s, true, kModeOff) == Verdict::kUnavailable);
    assert(s.effective(&v) && v == kModeOn);  // Last known state stays.

    // Charger off, then inverter off, before the first is confirmed.
    Setpoint q;
    q.update(true, kModeOn, 0);
    q.effective(&v);
    int64_t target = charger_target(v, false);
    assert(target == kModeInverterOnly && decide(q, true, target) == Verdict::kWrite);
    q.request(target, 0);
    q.effective(&v);
    target = inverter_target(v, false);
    assert(target == kModeOff && decide(q, true, target) == Verdict::kWrite);
    q.request(target, 100);
    assert(q.update(true, kModeOn, 200) == Setpoint::Event::kNone);
    assert(q.update(true, kModeInverterOnly, 300) == Setpoint::Event::kNone);
    assert(q.effective(&v) && v == kModeOff);
    assert(q.update(true, kModeOff, 400) == Setpoint::Event::kConfirmed);
    assert(q.update(true, kModeOff, 500) == Setpoint::Event::kNone);

    // An ignored write falls back to the reported state.
    Setpoint t;
    t.update(true, 0, 0);
    t.request(1, 0);
    assert(t.update(true, 0, Setpoint::kConfirmUs) == Setpoint::Event::kNone);
    assert(t.effective(&v) && v == 1);
    assert(t.update(true, 0, Setpoint::kConfirmUs + 1) == Setpoint::Event::kTimedOut);
    assert(t.effective(&v) && v == 0);

    // Change made on the Cerbo.
    t.update(true, 1, Setpoint::kConfirmUs + 2);
    assert(t.effective(&v) && v == 1);
    std::puts("control_test: all passed");
}
