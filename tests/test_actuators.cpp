// =============================================================================
// EH3D-NODE-PNP-HEAD - tests/test_actuators.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-PNP-HEAD - tests/test_actuators.cpp: the generic actuators set by pin (on or off, PWM, inverted, the longest time) and the self-check of the head at the start
// (the sensor at rest, the valve and the pump, the vacuum that must fall again, the lights), on the simulator with a fixed seed. No pin is driven and no valve has opened.
#include <string>
#include <vector>

#include "../core/head_selftest.hpp"
#include "../core/head_sim.hpp"
#include "check.hpp"

using namespace pnp_head;

namespace {

struct Rig {
    Settings s;
    SimPlant plant;
    Node node;
    explicit Rig(Settings in, std::uint32_t seed = 5) : s(in), plant(s, seed), node(s, plant) {
        plant.attach(&node.head());
        node.start();
    }
};

Settings with_actuators() {
    Settings s;
    s.token = "tok";
    s.actuator[0].pin = 10;
    s.actuator[1].pin = 11;
    s.actuator[1].mode = ActuatorMode::Pwm;
    s.actuator[2].pin = 12;
    s.actuator[2].inverted = true;
    s.actuator[3].pin = 13;
    s.actuator[3].max_on_s = 2;
    return s;
}

const NozzleCheck* of(const SelfTestReport& r, int n) {
    for (const NozzleCheck& c : r.nozzles) if (c.nozzle == n) return &c;
    return nullptr;
}

}  // namespace

// --- the settings ---------------------------------------------------------------------------------------------------------------------------------------------------------------

TEST(no_actuator_exists_until_a_pin_is_named_and_every_order_to_it_is_refused) {
    Settings d;
    for (int n = 1; n <= kMaxActuators; ++n) CHECK(d.actuator[n - 1].pin == -1);
    Actuators a(d);
    for (int n = 1; n <= kMaxActuators; ++n) {
        CHECK(!a.configured(n));
        ActuatorResult r = a.set(n, 100, 0);
        CHECK(!r.ok && std::string(r.why) == "not_configured");
        CHECK(a.level(n) == 0 && !a.on(n));
    }
    CHECK(std::string(a.set(0, 100, 0).why) == "bad_actuator" && std::string(a.set(5, 100, 0).why) == "bad_actuator");
}

TEST(the_settings_of_the_actuators_and_of_the_self_check_are_read_written_and_bounded) {
    Settings s;
    const std::string text = "actuator_1_pin = 10\nactuator_1_mode = pwm\nactuator_1_inverted = 1\nactuator_1_max_on_s = 5\nactuator_4_pin = 48\nselftest_min_kpa = 8\nselftest_release_ms = 900\n";
    CHECK(parse_settings(text, s).empty());
    CHECK(s.actuator[0].pin == 10 && s.actuator[0].mode == ActuatorMode::Pwm && s.actuator[0].inverted && s.actuator[0].max_on_s == 5 && s.actuator[3].pin == 48);
    CHECK(s.selftest_min_kpa == 8.0 && s.selftest_release_ms == 900);
    Settings back;
    CHECK(parse_settings(settings_text(s), back).empty());
    CHECK(back.actuator[0].pin == 10 && back.actuator[0].mode == ActuatorMode::Pwm && back.actuator[0].inverted && back.actuator[0].max_on_s == 5 && back.actuator[3].pin == 48);
    CHECK(back.selftest_min_kpa == 8.0 && back.selftest_release_ms == 900);
    for (const char* line : {"actuator_1_pin = 49", "actuator_1_pin = -2", "actuator_1_mode = servo", "actuator_1_inverted = maybe", "actuator_1_max_on_s = 0", "actuator_1_max_on_s = 86401",
                             "actuator_5_pin = 3", "actuator_0_pin = 3", "actuator_1_colour = 3", "selftest_min_kpa = 0", "selftest_min_kpa = 41", "selftest_release_ms = 99",
                             "selftest_release_ms = 5001"}) {
        Settings t;
        CHECK(!parse_settings(std::string(line) + "\n", t).empty());
        CHECK(settings_text(t) == settings_text(Settings()));  // the default stays
    }
    Settings twice;
    std::vector<Problem> p = parse_settings("actuator_1_pin = 7\nactuator_2_pin = 7\n", twice);
    CHECK(p.size() == 1 && p[0].key == "actuator_2_pin" && twice.actuator[0].pin == 7 && twice.actuator[1].pin == -1);  // two on one pin would fight
}

// --- the actuators -----------------------------------------------------------------------------------------------------------------------------------------------------------

TEST(a_generic_actuator_follows_its_pin_and_its_longest_time) {
    Actuators a(with_actuators());
    CHECK(a.configured(1) && a.pin(1) == 10 && a.pin(3) == 12);
    // on or off: only the two values
    CHECK(a.set(1, 100, 1000).ok && a.on(1) && a.level(1) == 100);
    CHECK(!a.set(1, 50, 1000).ok && std::string(a.set(1, 50, 1000).why) == "bad_argument" && a.level(1) == 100);
    CHECK(a.set(1, 0, 1000).ok && !a.on(1) && a.level(1) == 0);
    // PWM: any duty from 0 to 100
    CHECK(a.set(2, 35, 1000).ok && a.level(2) == 35);
    CHECK(!a.set(2, 101, 1000).ok && !a.set(2, -1, 1000).ok && a.level(2) == 35);
    // inverted: the pin is high when it is off, low when it is on
    CHECK(a.level(3) == 100 || a.level(3) == 0);
    CHECK(a.set(3, 0, 1000).ok && a.level(3) == 100);
    CHECK(a.set(3, 100, 1000).ok && a.level(3) == 0);
    // the longest time: switched off at the limit, and it refuses to start again until it is told to stop
    CHECK(a.set(4, 100, 1000).ok);
    a.tick(2500);
    CHECK(a.on(4));
    a.tick(3000);
    CHECK(!a.on(4) && a.timed_out(4));
    ActuatorResult again = a.set(4, 100, 3010);
    CHECK(!again.ok && std::string(again.why) == "timed_out");
    CHECK(a.set(4, 0, 3020).ok && !a.timed_out(4));
    CHECK(a.set(4, 100, 3030).ok && a.on(4));
}

TEST(the_safe_state_switches_every_actuator_off_and_refuses_to_start_one) {
    Rig r(with_actuators());
    CHECK(r.node.actuators().set(1, 100, r.node.now_ms()).ok && r.node.actuators().set(2, 80, r.node.now_ms()).ok);
    CHECK(r.node.actuators().on(1) && r.node.actuators().on(2));
    r.node.wait(r.s.link_lost_ms + 200);   // the server says nothing: the head is safe
    CHECK(r.node.head().safe());
    CHECK(!r.node.actuators().on(1) && !r.node.actuators().on(2));
    ActuatorResult refused = r.node.actuators().set(1, 100, r.node.now_ms());
    CHECK(!refused.ok && std::string(refused.why) == "safe_state");
    CHECK(r.node.actuators().set(1, 0, r.node.now_ms()).ok);   // switching off is always accepted
    CHECK(r.node.head().ack(0, r.node.now_ms()).ok == false);  // still silent: it cannot be cleared by itself
    for (int i = 0; i < 4; ++i) {   // the server is heard again, reading the status for three seconds
        if (i > 0) r.node.wait(1000);
        r.node.handle("GET /api/status HTTP/1.1", "tok");
    }
    CHECK(r.node.head().ack(0, r.node.now_ms()).ok);
    r.node.wait(20);
    CHECK(r.node.actuators().set(1, 100, r.node.now_ms()).ok);
}

TEST(a_network_stop_switches_the_actuators_off_with_and_without_the_token) {
    Rig r(with_actuators());
    CHECK(r.node.actuators().set(1, 100, r.node.now_ms()).ok && r.node.actuators().set(2, 80, r.node.now_ms()).ok);
    CHECK(r.node.handle("POST /api/stop HTTP/1.1", "tok").status == 200);
    CHECK(!r.node.actuators().on(1) && !r.node.actuators().on(2));
    CHECK(r.node.actuators().set(1, 100, r.node.now_ms()).ok);  // it is not latched: the server may start it again
    r.node.handle("POST /api/stop HTTP/1.1", "");
    CHECK(!r.node.actuators().on(1));
}

TEST(an_actuator_that_stays_on_too_long_is_switched_off_by_the_node_itself) {
    Settings s = with_actuators();
    s.link_lost_ms = 600000;
    Rig r(s);
    CHECK(r.node.actuators().set(4, 100, r.node.now_ms()).ok);
    r.node.wait(1500);
    CHECK(r.node.actuators().on(4));
    r.node.wait(1000);
    CHECK(!r.node.actuators().on(4) && r.node.actuators().timed_out(4));
}

// --- the self-check ------------------------------------------------------------------------------------------------------------------------------------------------------------

TEST(the_self_check_at_the_start_passes_on_a_head_that_works_and_leaves_it_as_it_was) {
    Settings s;
    s.token = "tok";
    s.link_lost_ms = 600000;
    Rig r(s);
    r.node.head().set_light(30, 40);
    SelfTestReport rep = self_test(r.node);
    CHECK(rep.ran && rep.ok && rep.why == "ok" && rep.lights_ok);
    CHECK(rep.nozzles.size() == 2);
    for (const NozzleCheck& c : rep.nozzles) CHECK(c.ok && c.code == "none" && c.result == "ok");
    CHECK(r.node.head().light_up() == 30 && r.node.head().light_down() == 40);
    for (int n = 1; n <= 2; ++n) {
        CHECK(r.node.head().nozzle(n).phase == Phase::Idle && !r.node.head().nozzle(n).valve && r.node.head().nozzle(n).alarm == Alarm::None);
    }
    CHECK(!r.node.head().pump());
}

TEST(the_self_check_at_the_start_finds_a_valve_that_does_not_open) {
    Settings s;
    s.link_lost_ms = 600000;
    Rig r(s);
    r.plant.pump_pulls = false;   // the pump does not pull, or the valve does not open: the nozzle makes no vacuum
    SelfTestReport rep = self_test(r.node);
    CHECK(rep.ran && !rep.ok && rep.why == "failed");
    for (const NozzleCheck& c : rep.nozzles) CHECK(!c.ok && c.code == "HEAD-T02" && c.result == "valve_makes_no_vacuum");
}

TEST(the_self_check_finds_a_vacuum_that_does_not_fall_a_sensor_that_is_off_and_a_part_under_the_nozzle) {
    Settings s;
    s.link_lost_ms = 600000;
    {
        Rig r(s);
        r.plant.holds_vacuum[1] = true;
        SelfTestReport rep = self_test(r.node);
        CHECK(rep.ran && !rep.ok);
        CHECK(of(rep, 1) && of(rep, 1)->ok);
        CHECK(of(rep, 2) && of(rep, 2)->code == "HEAD-T03" && of(rep, 2)->result == "vacuum_stays_after_close");
    }
    {
        Rig r(s);
        r.plant.crazy[0] = true;     // a sensor that reads what cannot be real
        r.node.wait(100);
        SelfTestReport rep = self_test(r.node);   // the nozzle already holds the fault of the sensor: the check does not start
        CHECK(!rep.ran && rep.why == "fault" && rep.nozzles.empty());
    }
    {
        Rig r(s);
        r.plant.part[0] = true;      // a part under the nozzle: the valve works, but the check needs the nozzle free
        SelfTestReport rep = self_test(r.node);
        CHECK(rep.ran && !rep.ok);
        CHECK(of(rep, 1) && of(rep, 1)->code == "HEAD-T04" && of(rep, 1)->result == "part_under_nozzle");
        CHECK(of(rep, 2) && of(rep, 2)->ok);
    }
}

TEST(the_self_check_does_not_start_in_the_safe_state_or_with_a_nozzle_busy_and_touches_nothing) {
    Settings s;
    s.link_lost_ms = 600000;
    {
        Rig r(s);
        r.node.head().pick(1, r.node.now_ms());
        SelfTestReport rep = self_test(r.node);
        CHECK(!rep.ran && rep.why == "busy" && rep.nozzles.empty());
        CHECK(r.node.head().nozzle(1).phase == Phase::Evacuating);
    }
    {
        Settings t;   // the default watch of two seconds: with nobody asking, the head is safe after it
        Rig r(t);
        r.node.wait(t.link_lost_ms + 200);
        CHECK(r.node.head().safe());
        SelfTestReport rep = self_test(r.node);
        CHECK(!rep.ran && rep.why == "safe_state");
        CHECK(!r.node.head().pump() && !r.node.head().nozzle(1).valve);
    }
}

TEST(a_vacuum_switch_cannot_measure_the_valve_and_the_check_says_so) {
    Settings s;
    s.link_lost_ms = 600000;
    s.sensor[0] = SensorKind::Digital;
    Rig r(s);
    SelfTestReport rep = self_test(r.node);
    CHECK(rep.ran && rep.ok);
    CHECK(of(rep, 1) && of(rep, 1)->ok && of(rep, 1)->result == "valve_not_measurable");
    CHECK(of(rep, 2) && of(rep, 2)->result == "ok");
}

TEST(every_code_of_the_self_check_is_different_and_has_the_form_of_a_code) {
    std::vector<const char*> codes = all_selftest_codes();
    CHECK(codes.size() == 5);
    for (std::size_t i = 0; i < codes.size(); ++i) {
        CHECK(std::string(codes[i]).rfind("HEAD-T0", 0) == 0);
        for (std::size_t j = 0; j < i; ++j) CHECK(std::string(codes[i]) != codes[j]);
    }
    for (const char* a : all_alarm_codes()) for (const char* c : codes) CHECK(std::string(a) != c);
    for (const char* f : all_fault_codes()) for (const char* c : codes) CHECK(std::string(f) != c);
}

int main() { return check::run_all("actuators"); }
