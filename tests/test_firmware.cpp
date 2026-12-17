// =============================================================================
// EH3D-NODE-PNP-HEAD - tests/test_firmware.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-PNP-HEAD - tests/test_firmware.cpp: the layer between the pins and the rules of the node, run on simulated pins (outputs with a read-back, the line "nozzles lifted",
// the bytes of an HTTP request) and the routes of the network for the generic actuators and the paste dispenser. No pin is driven and no dispenser has been tried.
#include <map>
#include <string>
#include <vector>

#include "../core/head_firmware.hpp"
#include "check.hpp"

using namespace pnp_head;

namespace {

struct SimOutputs : OutputPort {
    std::map<int, int> level;      // what was written last
    std::map<int, int> follow_as;  // a pin that answers this level whatever is written (a valve that sticks, a wire that is cut)
    std::vector<std::string> log;
    void write(int pin, int level_pct) override { level[pin] = level_pct; log.push_back(std::to_string(pin) + "=" + std::to_string(level_pct)); }
    int read_back(int pin) override {
        const std::map<int, int>::const_iterator f = follow_as.find(pin);
        if (f != follow_as.end()) return f->second;
        return level[pin];
    }
};

Settings with_dispenser() {
    Settings s;
    s.token = "tok";
    s.actuator[0].pin = 10;
    s.actuator[1].pin = 11;
    s.actuator[1].mode = ActuatorMode::Pwm;
    s.dispenser_actuator = 2;
    s.dispenser_pressure_pct = 40;
    s.dispenser_pulse_ms = 40;
    s.dispenser_retract_ms = 30;
    s.dispenser_prime_ms = 200;
    return s;
}

struct Rig {
    Settings s;
    SimPlant plant;
    Node node;
    explicit Rig(Settings in, std::uint32_t seed = 5) : s(in), plant(s, seed), node(s, plant) {
        plant.attach(&node.head());
        node.start();
    }
    Response get(const std::string& target, bool with_token = true) { return node.handle("GET " + target + " HTTP/1.1", with_token ? "tok" : ""); }
    Response post(const std::string& target, bool with_token = true) { return node.handle("POST " + target + " HTTP/1.1", with_token ? "tok" : ""); }
};

bool has(const std::string& body, const std::string& piece) { return body.find(piece) != std::string::npos; }

}  // namespace

TEST(an_output_that_follows_is_ok_and_one_that_does_not_is_switched_off_and_held) {
    SimOutputs port;
    OutputBank bank(port, 10);
    CHECK(bank.drive(10, 100).ok && port.level[10] == 100);
    CHECK(bank.drive(11, 40).ok);
    port.follow_as[10] = 0;  // the valve sticks closed
    const OutputCheck bad = bank.drive(10, 100);
    CHECK(!bad.ok && std::string(bad.why) == "no_follow" && bad.wanted == 100 && bad.seen == 0);
    CHECK(port.level[10] == 0);      // it was written to 0 at once
    CHECK(bank.held(10) && !bank.held(11) && bank.faults() == 1);
    CHECK(std::string(bank.drive(10, 100).why) == "output_fault" && port.level[10] == 0);   // held: only 0 is accepted
    port.follow_as[10] = 0;
    CHECK(bank.drive(10, 0).ok);
    port.follow_as.clear();
    bank.release(10);
    CHECK(!bank.held(10) && bank.drive(10, 100).ok && port.level[10] == 100);
}

TEST(a_level_out_of_range_writes_nothing_and_a_small_difference_is_inside_the_tolerance) {
    SimOutputs port;
    OutputBank bank(port, 10);
    CHECK(std::string(bank.drive(10, 101).why) == "out_of_range" && std::string(bank.drive(10, -1).why) == "out_of_range");
    CHECK(port.log.empty());
    port.follow_as[11] = 95;
    CHECK(bank.drive(11, 100).ok);   // 5 away: inside the tolerance
    port.follow_as[11] = 85;
    CHECK(!bank.drive(11, 100).ok);  // 15 away: not
}

TEST(the_levels_of_the_configured_actuators_are_written_with_their_inversion) {
    Settings s = with_dispenser();
    s.actuator[2].pin = 12;
    s.actuator[2].inverted = true;
    Actuators acts(s);
    SimOutputs port;
    OutputBank bank(port, 10);
    CHECK(acts.set(1, 100, 0).ok && acts.set(2, 40, 0).ok);
    CHECK(bank.apply(acts) == 0);
    CHECK(port.level[10] == 100 && port.level[11] == 40 && port.level[12] == 100);  // the inverted one is high while it is off
    CHECK(port.level.count(13) == 0);                                             // the fourth has no pin: nothing is written to it
    port.follow_as[11] = 0;
    CHECK(bank.apply(acts) == 1 && bank.held(11));
}

TEST(the_line_of_the_lifted_nozzles_is_high_only_while_every_nozzle_is_up_and_the_head_is_not_safe) {
    Rig r(with_dispenser());
    CHECK(r.node.head().xy_clear() && xy_clear_pin_level(r.node.head()));
    CHECK(!xy_clear_pin_level(r.node.head(), false));  // active low
    CHECK(r.node.head().move_z(1, 3.0).ok);            // a nozzle goes down
    CHECK(!r.node.head().xy_clear() && !xy_clear_pin_level(r.node.head()));
    CHECK(xy_clear_pin_level(r.node.head(), false));   // active low: the inactive level is high
    Rig q(with_dispenser());
    q.node.step(static_cast<std::uint32_t>(q.s.link_lost_ms) + 200u);  // the server is never heard: the head is safe
    CHECK(q.node.head().safe() && !xy_clear_pin_level(q.node.head()));
}

TEST(the_bytes_of_a_request_reach_the_node_and_the_token_is_taken_only_from_the_header) {
    Rig r(with_dispenser());
    const std::string out = serve_http(r.node, "GET /api/status HTTP/1.1\r\nHost: node\r\n\r\n");
    CHECK(out.rfind("HTTP/1.1 200 OK\r\n", 0) == 0);
    const std::size_t split = out.find("\r\n\r\n");
    CHECK(split != std::string::npos);
    const std::string body = out.substr(split + 4);
    CHECK(has(out, "Content-Length: " + std::to_string(body.size()) + "\r\n") && has(body, "\"nozzle_count\"") && !has(body, "tok"));
    CHECK(serve_http(r.node, "GET /api/nozzle?n=1 HTTP/1.1\r\n\r\n").rfind("HTTP/1.1 401", 0) == 0);
    CHECK(serve_http(r.node, "GET /api/nozzle?n=1 HTTP/1.1\r\nAuthorization: Bearer tok\r\n\r\n").rfind("HTTP/1.1 200", 0) == 0);
    CHECK(serve_http(r.node, "GET /api/nozzle?n=1 HTTP/1.1\r\nauthorization:   bearer tok\r\n\r\n").rfind("HTTP/1.1 200", 0) == 0);
    CHECK(serve_http(r.node, "GET /api/nozzle?n=1 HTTP/1.1\r\nAuthorization: Bearer tokk\r\n\r\n").rfind("HTTP/1.1 401", 0) == 0);
    CHECK(serve_http(r.node, "GET /api/nozzle?n=1 HTTP/1.1\r\nAuthorization: Basic tok\r\n\r\n").rfind("HTTP/1.1 401", 0) == 0);
    CHECK(serve_http(r.node, "GET /api/nozzle?n=1&token=tok HTTP/1.1\r\n\r\n").rfind("HTTP/1.1 401", 0) == 0);
}

TEST(a_request_that_is_too_long_cut_short_or_with_a_body_is_refused_with_its_status) {
    Rig r(with_dispenser());
    CHECK(serve_http(r.node, std::string(kMaxRequestBytes + 1, 'a')).rfind("HTTP/1.1 413", 0) == 0);
    CHECK(serve_http(r.node, "GET /api/status HTTP/1.1\r\nHost: node").rfind("HTTP/1.1 400", 0) == 0);
    CHECK(serve_http(r.node, "POST /api/stop HTTP/1.1\r\nContent-Length: 2\r\n\r\n{}").rfind("HTTP/1.1 400", 0) == 0);
    CHECK(serve_http(r.node, "GET /api/nothing HTTP/1.1\r\n\r\n").rfind("HTTP/1.1 404", 0) == 0);
    CHECK(serve_http(r.node, "POST /api/status HTTP/1.1\r\n\r\n").rfind("HTTP/1.1 405", 0) == 0);
}

TEST(the_settings_in_storage_are_read_and_a_text_that_cannot_be_read_gives_the_defaults) {
    CHECK(load_settings("").from_defaults);
    CHECK(load_settings(std::string(9000, 'x')).from_defaults);
    const LoadedSettings ok = load_settings("nozzles = 2\n");
    CHECK(!ok.from_defaults && ok.problems.empty() && ok.settings.nozzles == 2);
    const LoadedSettings bad = load_settings("nozzles = 2\nnobody = 1\n");
    CHECK(!bad.from_defaults && bad.problems.size() == 1 && bad.settings.nozzles == 2);
    Settings s;
    s.token = "secret";
    CHECK(!has(settings_text(s), "secret"));
}

TEST(a_generic_actuator_is_read_and_set_through_the_network) {
    Rig r(with_dispenser());
    Response a = r.get("/api/actuator?id=1");
    CHECK(a.status == 200 && has(a.body, "\"configured\":true") && has(a.body, "\"pin\":10") && has(a.body, "\"mode\":\"onoff\"") && has(a.body, "\"percent\":0"));
    a = r.post("/api/actuator?id=1&percent=100");
    CHECK(a.status == 200 && has(a.body, "\"ok\":true") && has(a.body, "\"percent\":100") && has(a.body, "\"level\":100"));
    CHECK(r.node.actuators().on(1));
    CHECK(r.post("/api/actuator?id=1&percent=0").status == 200 && !r.node.actuators().on(1));
    a = r.post("/api/actuator?id=2&percent=35");
    CHECK(a.status == 200 && has(a.body, "\"mode\":\"pwm\"") && has(a.body, "\"percent\":35"));
}

TEST(an_order_to_an_actuator_that_does_not_fit_is_refused_with_its_status) {
    Rig r(with_dispenser());
    CHECK(r.post("/api/actuator?id=1&percent=50").status == 400);         // a level between on and off of an on-off actuator
    CHECK(has(r.post("/api/actuator?id=1&percent=50").body, "bad_argument"));
    CHECK(r.post("/api/actuator?id=9&percent=100").status == 400);
    CHECK(r.post("/api/actuator?id=1").status == 400);
    CHECK(r.post("/api/actuator?id=1&percent=101").status == 400);
    CHECK(r.get("/api/actuator?id=0").status == 400);
    const Response none = r.post("/api/actuator?id=3&percent=100");       // no pin was named for the third
    CHECK(none.status == 409 && has(none.body, "not_configured"));
    CHECK(r.post("/api/actuator?id=1&percent=100", false).status == 401 && r.get("/api/actuator?id=1", false).status == 401);
    CHECK(r.get("/api/dispenser", false).status == 401);
}

TEST(the_dispenser_pulses_pulls_back_and_the_pulse_never_overlaps_the_one_before) {
    Rig r(with_dispenser());
    Response d = r.get("/api/dispenser");
    CHECK(d.status == 200 && has(d.body, "\"configured\":true") && has(d.body, "\"phase\":\"idle\"") && has(d.body, "\"pulses\":0"));
    d = r.post("/api/dispenser/pulse");
    CHECK(d.status == 200 && has(d.body, "\"phase\":\"pulsing\"") && has(d.body, "\"busy\":true") && has(d.body, "\"pulses\":1"));
    CHECK(r.node.actuators().level(2) == 40);
    const Response again = r.post("/api/dispenser/pulse");
    CHECK(again.status == 409 && has(again.body, "busy"));
    r.node.step(50);   // the pulse is over: the pump is off and the pull back runs
    CHECK(r.node.actuators().level(2) == 0 && r.node.dispenser().phase() == DispenserPhase::Retracting);
    CHECK(r.post("/api/dispenser/pulse").status == 409);   // not during the pull back
    r.node.step(100);
    CHECK(r.node.dispenser().phase() == DispenserPhase::Idle);
    CHECK(r.post("/api/dispenser/pulse").status == 200);
}

TEST(a_priming_runs_and_a_stop_ends_whatever_runs) {
    Rig r(with_dispenser());
    CHECK(r.post("/api/dispenser/prime").status == 200 && r.node.dispenser().phase() == DispenserPhase::Priming && r.node.actuators().level(2) == 40);
    const Response stopped = r.post("/api/dispenser/stop");
    CHECK(stopped.status == 200 && has(stopped.body, "\"phase\":\"idle\"") && r.node.actuators().level(2) == 0);
    CHECK(r.post("/api/dispenser/pulse").status == 200);
    CHECK(r.post("/api/stop").status == 200);   // a general stop ends a dispenser that runs too
    CHECK(r.node.dispenser().phase() == DispenserPhase::Idle && r.node.actuators().level(2) == 0);
}

TEST(the_dispenser_is_refused_without_its_actuator_without_a_priming_and_in_the_safe_state) {
    Settings none;
    none.token = "tok";
    Rig a(none);
    const Response no = a.post("/api/dispenser/pulse");
    CHECK(no.status == 409 && has(no.body, "not_configured") && has(a.get("/api/dispenser").body, "\"configured\":false"));
    Settings s = with_dispenser();
    s.dispenser_prime_ms = 0;
    Rig b(s);
    const Response p = b.post("/api/dispenser/prime");
    CHECK(p.status == 409 && has(p.body, "no_priming"));
    Rig c(with_dispenser());
    c.node.step(static_cast<std::uint32_t>(c.s.link_lost_ms) + 200u);   // the server is never heard
    CHECK(c.node.head().safe());
    const Response safe = c.post("/api/dispenser/pulse");
    CHECK(safe.status == 409 && has(safe.body, "safe_state"));
}

int main() { return check::run_all("firmware"); }
