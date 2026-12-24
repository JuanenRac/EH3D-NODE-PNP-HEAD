// =============================================================================
// EH3D-NODE-PNP-HEAD - tests/test_stop.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-PNP-HEAD - tests/test_stop.cpp: the physical stop button on the simulator: off by default, pressed, broken wire, bounce, the latch and the reset.
#include <string>

#include "../core/head_node.hpp"
#include "check.hpp"

using namespace pnp_head;

namespace {

struct Rig {
    Settings s;
    SimPlant plant;
    Node node;
    explicit Rig(Settings in) : s(in), plant(s, 3), node(s, plant) {
        plant.attach(&node.head());
        node.start();
    }
    Response get(const std::string& target) { return node.handle("GET " + target + " HTTP/1.1", "secret-token"); }
    Response post(const std::string& target) { return node.handle("POST " + target + " HTTP/1.1", "secret-token"); }
    bool says(const std::string& piece) { return get("/api/status").body.find(piece) != std::string::npos; }
    // the server reads the status for three seconds, as it does before a person acknowledges
    void server_returns() {
        for (int i = 0; i < 4; ++i) {
            if (i > 0) node.step(1000);
            get("/api/status");
        }
    }
};

Settings wired() {
    Settings s;
    s.token = "secret-token";
    s.stop_input = StopMode::Nc;
    s.stop_pin = 7;
    s.link_lost_ms = 600000;
    s.actuator[0].pin = 10;
    return s;
}

bool idle_outputs(const Rig& r) {
    const Head& h = r.node.head();
    if (h.pump() || h.light_up() != 0 || h.light_down() != 0 || r.node.actuators().percent(1) != 0) return false;
    for (int n = 1; n <= h.count(); ++n)
        if (h.nozzle(n).valve || h.nozzle(n).blow || h.nozzle(n).z != h.nozzle(n).z_target || h.nozzle(n).a != h.nozzle(n).a_target) return false;
    return true;
}

}  // namespace

TEST(the_stop_input_is_off_by_default_and_an_open_pin_does_not_stop_the_head) {
    Settings s;
    s.token = "secret-token";
    Rig r(s);
    r.plant.stop_wire_broken = true;
    r.node.step(100);
    CHECK(!r.node.head().safe() && !r.node.head().stop_latched());
    CHECK(r.says("\"stop_input\":\"off\"") && r.says("\"stop_pin\":-1") && r.says("\"stop_latched\":false"));
    CHECK(r.post("/api/nozzle/pick?n=1").status != 401);
}

TEST(a_closed_loop_lets_the_head_work) {
    Rig r(wired());
    r.node.step(200);
    CHECK(!r.node.head().safe() && !r.node.head().stop_open());
    CHECK(r.post("/api/z?n=1&mm=20").status == 200);
}

TEST(a_pressed_button_puts_the_outputs_safe_with_no_move_and_stays_until_a_reset) {
    Rig r(wired());
    r.plant.part[0] = true;
    CHECK(r.post("/api/z?n=2&mm=5").status == 200);
    CHECK(r.post("/api/nozzle/pick?n=1").status == 200);
    CHECK(r.post("/api/actuator?id=1&percent=100").status == 200);
    CHECK(r.post("/api/light?up=50&down=50").status == 200);
    r.plant.stop_button_pressed = true;
    r.node.step(10);
    CHECK(r.node.head().safe() && r.node.head().stop_latched());
    CHECK(idle_outputs(r));
    r.node.step(500);
    CHECK(r.node.head().nozzle(2).z == 5.0);   // the low nozzle does not go up after a physical stop
    CHECK(r.says("\"safe_reason\":\"stop_input\"") && r.says("\"safe_code\":\"HEAD-E01\"") && r.says("\"stop_open\":true"));
    CHECK(r.post("/api/nozzle/pick?n=1").status == 409);
    CHECK(r.post("/api/z?n=2&mm=30").status == 409);   // not even up
    CHECK(r.post("/api/z?n=2&mm=0").status == 409);
    CHECK(r.post("/api/actuator?id=1&percent=100").status == 409);
    CHECK(r.post("/api/light?up=10").status == 409);
    CHECK(r.post("/api/xy?moving=1").status == 409);
    CHECK(r.post("/api/ack").body.find("stop_pressed") != std::string::npos);
    r.plant.stop_button_pressed = false;
    r.node.step(200);
    CHECK(r.node.head().safe() && r.node.head().stop_latched() && !r.node.head().stop_open());   // releasing the button resets nothing
    CHECK(r.says("\"stop_latched\":true"));
    CHECK(r.post("/api/ack").body.find("still_active") != std::string::npos);   // the loop is closed, but no run of reads yet
    r.server_returns();
    CHECK(r.post("/api/ack").status == 200);
    CHECK(!r.node.head().safe() && !r.node.head().stop_latched());
    CHECK(r.post("/api/z?n=2&mm=30").status == 200);
}

TEST(a_broken_wire_stops_the_head_like_a_press) {
    Rig r(wired());
    r.node.step(100);
    r.plant.stop_wire_broken = true;
    r.node.step(10);
    CHECK(r.node.head().stop_latched() && r.node.head().safe());
    CHECK(r.post("/api/ack").status == 409);
}

TEST(a_wire_broken_at_power_up_holds_the_head_from_the_start) {
    Settings s = wired();
    SimPlant plant(s, 3);
    Node node(s, plant);
    plant.attach(&node.head());
    plant.stop_wire_broken = true;
    node.start();
    CHECK(node.head().safe() && node.head().stop_latched());
}

TEST(a_bouncing_press_stops_once_and_a_bouncing_release_is_not_taken_early) {
    Settings s = wired();
    s.stop_release_ms = 50;
    Rig r(s);
    r.plant.stop_bounce_ms = 30;
    r.plant.stop_button_pressed = true;
    r.node.step(100);
    CHECK(r.node.head().stop_latched() && r.node.head().stop_open());
    r.plant.stop_button_pressed = false;
    r.node.step(30);
    CHECK(r.node.head().stop_open());
    CHECK(r.post("/api/ack").status == 409);
    r.node.step(200);
    CHECK(!r.node.head().stop_open() && r.node.head().stop_latched());
    r.server_returns();
    CHECK(r.post("/api/ack").status == 200);
}

TEST(a_press_during_a_pick_ends_the_pick) {
    Settings s = wired();
    Rig r(s);
    r.plant.part[0] = true;
    Head& h = r.node.head();
    CHECK(h.pick(1, r.node.now_ms()).ok);
    r.plant.stop_button_pressed = true;
    r.node.step(20);
    CHECK(h.safe() && !h.pump() && !h.nozzle(1).valve);
}

TEST(nc_with_no_pin_holds_the_head_stopped) {
    Settings s;
    s.token = "secret-token";
    s.stop_input = StopMode::Nc;
    Rig r(s);
    CHECK(r.node.head().safe() && r.node.head().stop_latched());
    CHECK(r.post("/api/ack").status == 409);
}

TEST(the_settings_of_the_stop_input_are_read_bounded_and_keep_its_pin_to_itself) {
    Settings s;
    CHECK(s.stop_input == StopMode::Off && s.stop_pin == -1 && s.stop_release_ms == 50);
    CHECK(parse_settings("stop_input = nc\nstop_pin = 7\nstop_release_ms = 20\n", s).empty());
    CHECK(s.stop_input == StopMode::Nc && s.stop_pin == 7 && s.stop_release_ms == 20);
    Settings back;
    CHECK(parse_settings(settings_text(s), back).empty());
    CHECK(back.stop_input == StopMode::Nc && back.stop_pin == 7 && back.stop_release_ms == 20);
    Settings shared;
    CHECK(parse_settings("actuator_1_pin = 7\nxy_clear_pin = 7\nstop_input = nc\nstop_pin = 7\n", shared).size() == 2);
    CHECK(shared.actuator[0].pin == -1 && shared.xy_clear_pin == -1 && shared.stop_pin == 7);
    Settings no_pin;
    CHECK(parse_settings("stop_input = nc\nstop_pin = 99\n", no_pin).size() == 2);
    CHECK(no_pin.stop_input == StopMode::Nc && no_pin.stop_pin == -1);
    Settings typo;
    CHECK(parse_settings("stop_input = n\nstop_pin = 7\n", typo).size() == 1);
    CHECK(typo.stop_input == StopMode::Nc);
}

int main() { return check::run_all("stop"); }
