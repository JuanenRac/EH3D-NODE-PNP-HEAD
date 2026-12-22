// =============================================================================
// EH3D-NODE-PNP-HEAD - tests/test_axes.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-PNP-HEAD - tests/test_axes.cpp: the driver of an axis of Z or of rotation (settings judged, steps counted, the homing against a hard stop found by the stall)
// and the rack of nozzle tips with the state of the changer, on simulated pins. No motor has turned and no sensor has read a real tip.
#include <cstdint>
#include <string>
#include <vector>

#include "../core/head_axes.hpp"
#include "check.hpp"

using namespace pnp_head;

namespace {

/// A motor with a hard stop at each end: a step into a stop does not move it and the driver says "stalled".
struct SimStepper : StepperPort {
    long pos = 100;          // where the carriage really is, in micro-steps from the low hard stop
    long low_stop = 0;
    long high_stop = 4200;
    bool last_blocked = false;
    bool stall_noise = false;     // the stall output pulses once at the first step of a search (a spike)
    bool never_stalls = false;    // a driver whose stall output is dead
    int current = 0;
    int microsteps = 0;
    int steps_seen = 0;
    int current_calls = 0;
    int max_current_seen = 0;
    void step(int, bool forward) override {
        ++steps_seen;
        long next = pos + (forward ? 1 : -1);
        last_blocked = next < low_stop || next > high_stop;
        if (!last_blocked) pos = next;
    }
    bool stalled(int) override {
        if (never_stalls) return false;
        if (stall_noise && steps_seen == 1) return true;
        return last_blocked;
    }
    void set_current(int, int percent) override {
        current = percent;
        ++current_calls;
        if (percent > max_current_seen) max_current_seen = percent;
    }
    void set_microsteps(int, int m) override { microsteps = m; }
};

AxisConfig small_axis() {
    AxisConfig c;
    c.steps_per_mm = 80.0;
    c.min_mm = 0.0;
    c.max_mm = 50.0;
    c.backoff_mm = 1.0;
    c.homing_max_mm = 60.0;
    return c;
}

struct SimRack : RackPort {
    std::vector<bool> tip;
    std::vector<int> flip_every_read;   // slots whose sensor answers differently each time it is read
    int reads = 0;
    explicit SimRack(int n) : tip(static_cast<std::size_t>(n), false) {}
    bool present(int slot) override {
        ++reads;
        for (int s : flip_every_read) {
            if (s == slot) return (reads % 2) == 0;
        }
        return tip[static_cast<std::size_t>(slot)];
    }
};

}  // namespace

TEST(the_settings_of_an_axis_are_judged_before_the_driver_is_told_anything) {
    {
        SimStepper m;
        AxisConfig c = small_axis();
        AxisDriver a(m, 0, c);
        CHECK(a.configure().ok);
        CHECK(m.microsteps == 16 && m.current == c.current_pct);
    }
    struct Bad { const char* why; AxisConfig c; };
    std::vector<Bad> bad;
    { AxisConfig c = small_axis(); c.microsteps = 3; bad.push_back({"bad_microsteps", c}); }
    { AxisConfig c = small_axis(); c.microsteps = 512; bad.push_back({"bad_microsteps", c}); }
    { AxisConfig c = small_axis(); c.microsteps = 0; bad.push_back({"bad_microsteps", c}); }
    { AxisConfig c = small_axis(); c.current_pct = 90; bad.push_back({"bad_current", c}); }     // over the most that a setting may ask
    { AxisConfig c = small_axis(); c.current_pct = 0; bad.push_back({"bad_current", c}); }
    { AxisConfig c = small_axis(); c.homing_current_pct = 60; bad.push_back({"bad_current", c}); }   // the search is never stronger than the move
    { AxisConfig c = small_axis(); c.steps_per_mm = 0.5; bad.push_back({"bad_steps_per_mm", c}); }
    { AxisConfig c = small_axis(); c.steps_per_mm = 20000.0; bad.push_back({"bad_steps_per_mm", c}); }
    { AxisConfig c = small_axis(); c.min_mm = 50.0; bad.push_back({"bad_range", c}); }
    { AxisConfig c = small_axis(); c.backoff_mm = 60.0; bad.push_back({"bad_backoff", c}); }
    { AxisConfig c = small_axis(); c.homing_max_mm = 40.0; bad.push_back({"bad_homing", c}); }     // a search that cannot reach the stop
    { AxisConfig c = small_axis(); c.stall_confirm = 0; bad.push_back({"bad_homing", c}); }
    for (const Bad& b : bad) {
        SimStepper m;
        AxisDriver a(m, 0, b.c);
        const AxisResult r = a.configure();
        CHECK(!r.ok && std::string(r.why) == b.why);
        CHECK(m.microsteps == 0 && m.current == 0 && m.current_calls == 0);   // nothing was sent
    }
}

TEST(an_axis_that_is_not_homed_does_not_move_and_homing_finds_the_hard_stop_from_any_start) {
    for (long start : {100L, 2000L, 4150L, 1L}) {
        SimStepper m;
        m.pos = start;
        AxisDriver a(m, 0, small_axis());
        CHECK(a.move_to(10.0).ok == false);
        CHECK(a.configure().ok);
        CHECK(std::string(a.move_to(10.0).why) == "not_homed");
        CHECK(m.steps_seen == 0);
        const AxisResult h = a.home();
        CHECK(h.ok && a.homed());
        CHECK(m.pos == 80);                            // the stop (0) plus the back-off of 1 mm
        CHECK(a.position_mm() > 0.99 && a.position_mm() < 1.01);
        CHECK(m.current == 40);                        // the current of a move is back after the search
        CHECK(m.max_current_seen <= 40);
    }
}

TEST(a_stall_is_taken_only_after_several_steps_in_a_row_and_a_dead_output_is_never_a_position) {
    SimStepper spike;
    spike.pos = 2000;
    spike.stall_noise = true;
    AxisDriver a(spike, 0, small_axis());
    CHECK(a.configure().ok);
    CHECK(a.home().ok);
    CHECK(spike.pos == 80);                            // the spike at the first step did not end the search in the middle of the travel

    SimStepper dead;
    dead.pos = 2000;
    dead.never_stalls = true;
    AxisDriver b(dead, 0, small_axis());
    CHECK(b.configure().ok);
    const AxisResult r = b.home();
    CHECK(!r.ok && std::string(r.why) == "no_stall_found");
    CHECK(!b.homed());
    CHECK(r.steps == 4800);                            // the longest search (60 mm) and not one step more
    CHECK(dead.current == 40);                         // the current of a move is back even after a failed search
    CHECK(std::string(b.move_to(5.0).why) == "not_homed");
}

TEST(a_move_counts_its_steps_stays_inside_the_travel_and_a_stall_on_the_way_loses_the_position) {
    SimStepper m;
    m.pos = 900;
    AxisDriver a(m, 0, small_axis());
    CHECK(a.configure().ok);
    CHECK(a.home().ok);
    const long before = m.steps_seen;
    const AxisResult r = a.move_to(11.0);              // from 1 mm to 11 mm: 800 steps
    CHECK(r.ok && r.steps == 800);
    CHECK(m.steps_seen - before == 800);
    CHECK(m.pos == 880 && a.position_mm() > 10.99 && a.position_mm() < 11.01);
    CHECK(a.total_steps() == m.steps_seen);
    const long here = m.steps_seen;
    CHECK(std::string(a.move_to(51.0).why) == "out_of_range" && std::string(a.move_to(-0.5).why) == "out_of_range");
    CHECK(m.steps_seen == here);                       // a refused move sends nothing
    CHECK(a.move_to(11.0).ok && m.steps_seen == here); // already there
    m.high_stop = 1500;                                // something blocks the carriage on the way up
    const AxisResult s = a.move_to(30.0);
    CHECK(!s.ok && std::string(s.why) == "stalled");
    CHECK(!a.homed());
    CHECK(std::string(a.move_to(10.0).why) == "not_homed");
    m.high_stop = 4200;
    CHECK(a.home().ok && a.homed());                   // homed again, the same stop
    CHECK(m.pos == 80);
}

TEST(homing_twice_from_places_far_apart_ends_on_the_same_step) {
    long first = -1;
    for (long start : {5L, 700L, 3999L}) {
        SimStepper m;
        m.pos = start;
        AxisDriver a(m, 3, small_axis());
        CHECK(a.configure().ok && a.home().ok);
        if (first < 0) first = m.pos;
        CHECK(m.pos == first);
        CHECK(a.home().ok && m.pos == first);          // and again from where it stands
    }
}

TEST(the_rack_takes_a_tip_only_from_a_slot_that_has_one_and_gives_it_back_to_a_free_slot) {
    SimRack sim(4);
    sim.tip[0] = sim.tip[2] = true;
    Rack rack(sim, 4);
    CHECK(rack.scan().ok && rack.tips_in_rack() == 2);
    CHECK(rack.occupied(0) && !rack.occupied(1) && rack.occupied(2) && !rack.occupied(9));
    CHECK(std::string(rack.begin_take(1).why) == "slot_empty");
    CHECK(std::string(rack.begin_take(4).why) == "bad_slot" && std::string(rack.begin_take(-1).why) == "bad_slot");
    CHECK(rack.state() == ChangerState::Idle);
    CHECK(std::string(rack.begin_put(1).why) == "no_tip_on_head");
    CHECK(rack.begin_take(2).ok && rack.state() == ChangerState::Taking);
    CHECK(std::string(rack.begin_take(0).why) == "busy");
    sim.tip[2] = false;                                 // the head carries it away
    CHECK(rack.confirm().ok && rack.state() == ChangerState::Holding && rack.on_head() == 2);
    CHECK(std::string(rack.begin_take(0).why) == "tip_on_head");
    CHECK(std::string(rack.begin_put(0).why) == "slot_busy");   // that slot has another tip
    CHECK(rack.begin_put(3).ok && rack.state() == ChangerState::Putting);
    sim.tip[3] = true;
    CHECK(rack.confirm().ok && rack.state() == ChangerState::Idle && rack.on_head() == -1);
    CHECK(rack.tips_in_rack() == 2 && rack.occupied(3) && !rack.occupied(2));
    CHECK(std::string(rack.confirm().why) == "busy");   // nothing is waiting to be confirmed
}

TEST(a_tip_that_is_not_taken_or_not_put_is_a_fault_that_a_person_releases) {
    SimRack sim(3);
    sim.tip[1] = true;
    Rack rack(sim, 3);
    CHECK(rack.begin_take(1).ok);
    CHECK(std::string(rack.confirm().why) == "tip_not_taken");   // the sensor still sees it: the head did not take it
    CHECK(rack.state() == ChangerState::Fault && rack.on_head() == -1);
    CHECK(std::string(rack.begin_take(1).why) == "changer_fault" && std::string(rack.begin_put(0).why) == "changer_fault");
    CHECK(std::string(rack.watch().why) == "changer_fault");
    rack.release_fault();
    CHECK(rack.state() == ChangerState::Idle);
    sim.tip[1] = false;
    CHECK(rack.scan().ok && rack.tips_in_rack() == 0);
    sim.tip[1] = true;
    CHECK(rack.begin_take(1).ok);
    sim.tip[1] = false;
    CHECK(rack.confirm().ok && rack.on_head() == 1);
    CHECK(rack.begin_put(2).ok);
    CHECK(std::string(rack.confirm().why) == "tip_not_put");     // no sensor sees the tip in the slot
    CHECK(rack.state() == ChangerState::Fault);
}

TEST(a_sensor_that_does_not_agree_with_itself_changes_nothing_and_a_tip_that_moves_by_itself_is_seen) {
    SimRack sim(3);
    sim.tip[0] = true;
    Rack rack(sim, 3);
    CHECK(rack.scan().ok && rack.occupied(0));
    sim.flip_every_read.push_back(2);
    const RackResult r = rack.scan();
    CHECK(!r.ok && std::string(r.why) == "sensor_unstable");
    CHECK(rack.occupied(0) && rack.tips_in_rack() == 1);        // the last good picture is kept
    CHECK(std::string(rack.begin_take(0).why) == "sensor_unstable" && rack.state() == ChangerState::Idle);
    sim.flip_every_read.clear();
    CHECK(rack.watch().ok);
    CHECK(rack.watch().ok);
    sim.tip[1] = true;                                          // nobody asked for it
    const RackResult w = rack.watch();
    CHECK(!w.ok && std::string(w.why) == "tip_moved" && rack.state() == ChangerState::Fault);
    Rack small(sim, 0);                                          // a rack with no slot is one slot, never zero
    CHECK(small.slots() == 1);
    Rack big(sim, 99);
    CHECK(big.slots() == kMaxRackSlots);
}

int main() { return check::run_all("axes"); }
