// =============================================================================
// EH3D-NODE-PNP-HEAD - tests/test_dispenser.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-PNP-HEAD - tests/test_dispenser.cpp: the profile of a paste dispenser on a generic actuator (a pulse of a set width and pressure, the pull back after it, a priming), its
// settings and its refusals. The pump is the model of an actuator: no pin is driven and no dispenser has been tried.
#include <fstream>
#include <sstream>
#include <string>

#include "../core/head_dispenser.hpp"
#include "check.hpp"

using namespace pnp_head;

#ifndef PNP_HEAD_ROOT
#error "PNP_HEAD_ROOT must be the folder of the repository"
#endif

namespace {

Settings with_dispenser() {
    Settings s;
    s.actuator[1].pin = 11;
    s.actuator[1].mode = ActuatorMode::Pwm;
    s.dispenser_actuator = 2;
    s.dispenser_pressure_pct = 40;
    s.dispenser_pulse_ms = 40;
    s.dispenser_retract_ms = 30;
    s.dispenser_prime_ms = 200;
    return s;
}

}  // namespace

TEST(there_is_no_dispenser_until_its_actuator_is_named_and_every_order_is_refused) {
    Settings d;
    CHECK(d.dispenser_actuator == 0);
    Actuators a(d);
    Dispenser x(d, a);
    CHECK(!x.configured() && !x.busy());
    CHECK(!x.pulse(0).ok && std::string(x.pulse(0).why) == "not_configured");
    CHECK(!x.prime(0).ok && std::string(x.prime(0).why) == "not_configured");
    // an actuator that is named but has no pin is no dispenser either
    Settings none = with_dispenser();
    none.actuator[1].pin = -1;
    Actuators b(none);
    Dispenser y(none, b);
    CHECK(!y.configured() && std::string(y.pulse(0).why) == "not_configured");
    CHECK(x.pulses() == 0 && y.pulses() == 0);
}

TEST(a_pulse_has_its_width_its_pressure_and_the_pull_back_that_follows) {
    const Settings s = with_dispenser();
    Actuators a(s);
    Dispenser x(s, a);
    CHECK(x.configured());
    CHECK(x.pulse(1000).ok);
    CHECK(x.phase() == DispenserPhase::Pulsing && a.level(2) == 40);
    x.tick(1039);
    CHECK(x.phase() == DispenserPhase::Pulsing && a.level(2) == 40);
    // the width is up: the pump goes off at once and the pull back starts
    x.tick(1040);
    CHECK(x.phase() == DispenserPhase::Retracting && a.level(2) == 0);
    // a new pulse does not start during the pull back or during the pulse
    CHECK(!x.pulse(1050).ok && std::string(x.pulse(1050).why) == "busy");
    x.tick(1069);
    CHECK(x.busy());
    x.tick(1070);
    CHECK(!x.busy() && x.pulses() == 1);
    CHECK(x.pulse(1100).ok && x.pulses() == 2);
    // with no pull back the pump is idle as soon as the width is up
    Settings plain = s;
    plain.dispenser_retract_ms = 0;
    Actuators b(plain);
    Dispenser y(plain, b);
    CHECK(y.pulse(0).ok);
    y.tick(40);
    CHECK(!y.busy() && b.level(2) == 0);
}

TEST(an_on_off_pump_takes_the_whole_duty_and_an_inverted_one_has_its_pin_high_when_off) {
    Settings s = with_dispenser();
    s.actuator[1].mode = ActuatorMode::OnOff;
    s.actuator[1].inverted = true;
    Actuators a(s);
    Dispenser x(s, a);
    CHECK(a.level(2) == 100);  // inverted: off is a high pin
    CHECK(x.pulse(0).ok);
    CHECK(a.percent(2) == 100 && a.level(2) == 0);
    x.tick(40);
    CHECK(a.percent(2) == 0 && a.level(2) == 100);
}

TEST(the_safe_state_of_the_head_ends_a_pulse_and_refuses_the_next) {
    const Settings s = with_dispenser();
    Actuators a(s);
    Dispenser x(s, a);
    CHECK(x.pulse(0).ok && a.level(2) == 40);
    a.enter_safe();
    x.tick(1);
    CHECK(!x.busy() && a.level(2) == 0);
    CHECK(!x.pulse(2).ok && std::string(x.pulse(2).why) == "safe_state");
    CHECK(!x.prime(2).ok && std::string(x.prime(2).why) == "safe_state");
    a.leave_safe();
    CHECK(x.pulse(3).ok);
    // the pump that is on longer than its limit is switched off by the actuator and the dispenser lets go of it
    Settings limit = s;
    limit.actuator[1].max_on_s = 1;
    limit.dispenser_prime_ms = 1000;
    Actuators b(limit);
    Dispenser y(limit, b);
    CHECK(y.prime(0).ok);
    b.tick(1000);
    y.tick(1000);
    CHECK(!y.busy() && b.timed_out(2));
    CHECK(!y.pulse(1001).ok && std::string(y.pulse(1001).why) == "timed_out");
}

TEST(a_priming_runs_for_its_time_and_zero_means_none_is_allowed) {
    const Settings s = with_dispenser();
    Actuators a(s);
    Dispenser x(s, a);
    CHECK(x.prime(500).ok && x.phase() == DispenserPhase::Priming && a.level(2) == 40);
    x.tick(699);
    CHECK(x.busy() && a.level(2) == 40);
    x.tick(700);
    CHECK(!x.busy() && a.level(2) == 0 && x.pulses() == 0);
    // a stop ends it at once
    CHECK(x.prime(800).ok);
    x.stop();
    CHECK(!x.busy() && a.level(2) == 0);
    Settings none = s;
    none.dispenser_prime_ms = 0;
    Actuators b(none);
    Dispenser y(none, b);
    CHECK(!y.prime(0).ok && std::string(y.prime(0).why) == "no_priming" && b.level(2) == 0);
}

TEST(the_clock_that_wraps_round_does_not_end_a_pulse_early) {
    const Settings s = with_dispenser();
    Actuators a(s);
    Dispenser x(s, a);
    const std::uint32_t near_end = 0xFFFFFFF0u;
    CHECK(x.pulse(near_end).ok);
    x.tick(near_end + 20);  // still inside the 40 ms of the pulse, and the clock has gone past the end of its counter
    CHECK(x.phase() == DispenserPhase::Pulsing);
    x.tick(near_end + 40);
    CHECK(x.phase() == DispenserPhase::Retracting);
}

TEST(the_settings_of_the_dispenser_are_read_written_bounded_and_agree_with_the_pump) {
    Settings s;
    const std::string text = "actuator_2_pin = 11\nactuator_2_mode = pwm\nactuator_2_max_on_s = 10\ndispenser_actuator = 2\ndispenser_pressure_pct = 55\ndispenser_pulse_ms = 60\n"
                             "dispenser_retract_ms = 20\ndispenser_prime_ms = 3000\n";
    CHECK(parse_settings(text, s).empty());
    CHECK(s.dispenser_actuator == 2 && s.dispenser_pressure_pct == 55 && s.dispenser_pulse_ms == 60 && s.dispenser_retract_ms == 20 && s.dispenser_prime_ms == 3000);
    Settings back;
    CHECK(parse_settings(settings_text(s), back).empty());
    CHECK(back.dispenser_actuator == 2 && back.dispenser_pressure_pct == 55 && back.dispenser_pulse_ms == 60 && back.dispenser_retract_ms == 20 && back.dispenser_prime_ms == 3000);
    for (const char* line : {"dispenser_actuator = 5", "dispenser_actuator = -1", "dispenser_pressure_pct = 0", "dispenser_pressure_pct = 101", "dispenser_pulse_ms = 4",
                             "dispenser_pulse_ms = 5001", "dispenser_retract_ms = -1", "dispenser_retract_ms = 2001", "dispenser_prime_ms = 10001", "dispenser_prime_ms = x"}) {
        Settings t;
        CHECK(!parse_settings(std::string(line) + "\n", t).empty());
        CHECK(settings_text(t) == settings_text(Settings()));  // the default stays
    }
    // a dispenser on a pump that has no pin is no dispenser: it goes back to none, the safe way
    Settings nopin;
    CHECK(!parse_settings("dispenser_actuator = 1\n", nopin).empty() && nopin.dispenser_actuator == 0);
    // a pulse or a priming longer than the longest time of the pump would be cut off by it: no dispenser either
    Settings longpulse;
    CHECK(!parse_settings("actuator_1_pin = 9\nactuator_1_max_on_s = 1\ndispenser_actuator = 1\ndispenser_pulse_ms = 1500\n", longpulse).empty() && longpulse.dispenser_actuator == 0);
    Settings longprime;
    CHECK(!parse_settings("actuator_1_pin = 9\nactuator_1_max_on_s = 1\ndispenser_actuator = 1\ndispenser_prime_ms = 5000\n", longprime).empty() && longprime.dispenser_actuator == 0);
}

TEST(the_example_file_names_every_key_of_the_dispenser_and_leaves_it_off) {
    std::ifstream in(std::string(PNP_HEAD_ROOT) + "/head.cfg.example", std::ios::binary);
    std::ostringstream all;
    all << in.rdbuf();
    const std::string text = all.str();
    for (const char* key : {"dispenser_actuator", "dispenser_pressure_pct", "dispenser_pulse_ms", "dispenser_retract_ms", "dispenser_prime_ms"})
        CHECK(text.find(std::string(key) + " = ") != std::string::npos);
    Settings s;
    CHECK(parse_settings(text, s).empty());
    CHECK(s.dispenser_actuator == 0);
}

int main() { return check::run_all("dispenser"); }
