// =============================================================================
// EH3D-NODE-PNP-HEAD - core/head_axes.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-PNP-HEAD - core/head_axes.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
// Two pieces of the layer over the pins that a computer can run with simulated pins (evidence = simulator):
//   - the driver of one axis of Z or of rotation (PNPH-045): a stepper with a driver that is told its current and its micro-steps, moved in steps that are counted, and homed
//     without an end stop by looking for the stall of the motor against the hard stop (the stall must be seen on several steps in a row, and a search that ends without one
//     is a fault, never a position);
//   - the rack of nozzle tips and the state of the changer (PNPH-048): one presence sensor for each slot, a tip that is taken or put back only when the sensors agree before and
//     after, and a fault (held until a person releases it) when they do not.
// Nothing here touches a pin: the board gives a StepperPort and a RackPort and the tests give simulated ones. No motor, driver, rack or sensor has been tried.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <vector>

namespace pnp_head {

// ----------------------------------------------------------------------------- the stepper of an axis (PNPH-045)

/// The pins of the driver of the motors: one micro-step at a time, the stall output of the driver and the two settings it takes.
class StepperPort {
public:
    virtual ~StepperPort() = default;
    virtual void step(int axis, bool forward) = 0;
    virtual bool stalled(int axis) = 0;
    virtual void set_current(int axis, int percent) = 0;
    virtual void set_microsteps(int axis, int microsteps) = 0;
};

struct AxisConfig {
    double steps_per_mm = 80.0;      // micro-steps for each millimetre, 1 to 10000
    int microsteps = 16;             // 1, 2, 4, ... 256
    int current_pct = 40;            // the current of a move, 1 to max_current_pct
    int homing_current_pct = 25;     // the lower current of the search for the stall, 1 to current_pct
    int max_current_pct = 80;        // the most that a setting may ask
    double min_mm = 0.0;             // the position of the hard stop that the homing finds
    double max_mm = 50.0;
    double backoff_mm = 1.0;         // how far the axis leaves the stop after it was found
    double homing_max_mm = 60.0;     // the longest search; longer than the travel
    int stall_confirm = 3;           // how many steps in a row must show the stall
};

struct AxisResult {
    bool ok = true;
    const char* why = "";   // "" when ok; bad_*, not_homed, out_of_range, stalled, no_stall_found, busy_fault
    long steps = 0;         // the steps that were sent
};

class AxisDriver {
public:
    AxisDriver(StepperPort& port, int axis, const AxisConfig& cfg) : port_(port), axis_(axis), cfg_(cfg) {}

    /// Judges the settings and gives the driver its current and micro-steps. Nothing is sent when a setting is wrong.
    AxisResult configure() {
        AxisResult r;
        int m = cfg_.microsteps;
        if (m < 1 || m > 256 || (m & (m - 1)) != 0) return fail("bad_microsteps");
        if (cfg_.max_current_pct < 1 || cfg_.max_current_pct > 100) return fail("bad_current");
        if (cfg_.current_pct < 1 || cfg_.current_pct > cfg_.max_current_pct) return fail("bad_current");
        if (cfg_.homing_current_pct < 1 || cfg_.homing_current_pct > cfg_.current_pct) return fail("bad_current");
        if (!(cfg_.steps_per_mm >= 1.0 && cfg_.steps_per_mm <= 10000.0)) return fail("bad_steps_per_mm");
        if (!(cfg_.min_mm < cfg_.max_mm)) return fail("bad_range");
        if (!(cfg_.backoff_mm >= 0.0 && cfg_.backoff_mm < cfg_.max_mm - cfg_.min_mm)) return fail("bad_backoff");
        if (!(cfg_.homing_max_mm > cfg_.max_mm - cfg_.min_mm)) return fail("bad_homing");
        if (cfg_.stall_confirm < 1 || cfg_.stall_confirm > 20) return fail("bad_homing");
        port_.set_microsteps(axis_, cfg_.microsteps);
        port_.set_current(axis_, cfg_.current_pct);
        configured_ = true;
        return r;
    }

    bool homed() const { return homed_; }
    double position_mm() const { return static_cast<double>(pos_steps_) / cfg_.steps_per_mm + cfg_.min_mm; }
    long total_steps() const { return total_steps_; }

    /// Looks for the hard stop at the low end at the lower current. The position is known (the stop plus the back-off) only when the stall was seen on `stall_confirm` steps in a row.
    AxisResult home() {
        if (!configured_) return fail("not_configured");
        homed_ = false;
        AxisResult r;
        port_.set_current(axis_, cfg_.homing_current_pct);
        long limit = static_cast<long>(std::ceil(cfg_.homing_max_mm * cfg_.steps_per_mm));
        int run = 0;
        bool found = false;
        for (long i = 0; i < limit; ++i) {
            port_.step(axis_, false);
            ++r.steps;
            if (port_.stalled(axis_)) {
                if (++run >= cfg_.stall_confirm) { found = true; break; }
            } else {
                run = 0;
            }
        }
        port_.set_current(axis_, cfg_.current_pct);
        total_steps_ += r.steps;
        if (!found) { r.ok = false; r.why = "no_stall_found"; return r; }
        long back = static_cast<long>(std::llround(cfg_.backoff_mm * cfg_.steps_per_mm));
        for (long i = 0; i < back; ++i) { port_.step(axis_, true); ++r.steps; ++total_steps_; }
        pos_steps_ = back;
        homed_ = true;
        return r;
    }

    /// Moves to a place inside the travel, step by step. A stall on the way ends the move and the position is unknown again: the axis has to be homed.
    AxisResult move_to(double mm) {
        AxisResult r;
        if (!configured_) return fail("not_configured");
        if (!homed_) return fail("not_homed");
        if (!(mm >= cfg_.min_mm && mm <= cfg_.max_mm)) return fail("out_of_range");
        long target = static_cast<long>(std::llround((mm - cfg_.min_mm) * cfg_.steps_per_mm));
        while (pos_steps_ != target) {
            bool forward = target > pos_steps_;
            port_.step(axis_, forward);
            ++r.steps;
            ++total_steps_;
            if (port_.stalled(axis_)) {
                homed_ = false;
                r.ok = false;
                r.why = "stalled";
                return r;
            }
            pos_steps_ += forward ? 1 : -1;
        }
        return r;
    }

private:
    AxisResult fail(const char* why) const {
        AxisResult r;
        r.ok = false;
        r.why = why;
        return r;
    }

    StepperPort& port_;
    int axis_;
    AxisConfig cfg_;
    bool configured_ = false;
    bool homed_ = false;
    long pos_steps_ = 0;
    long total_steps_ = 0;
};

// ----------------------------------------------------------------------------- the rack of nozzle tips and the changer (PNPH-048)

constexpr int kMaxRackSlots = 16;

/// The presence sensors of the rack: true when a nozzle tip sits in the slot.
class RackPort {
public:
    virtual ~RackPort() = default;
    virtual bool present(int slot) = 0;
};

enum class ChangerState { Idle, Taking, Holding, Putting, Fault };

struct RackResult {
    bool ok = true;
    const char* why = "";   // "" when ok; bad_slot, slot_empty, slot_busy, tip_on_head, no_tip_on_head, busy, sensor_unstable, tip_not_taken, tip_not_put, tip_moved, changer_fault
};

class Rack {
public:
    Rack(RackPort& port, int slots) : port_(port), slots_(slots < 1 ? 1 : (slots > kMaxRackSlots ? kMaxRackSlots : slots)), seen_(static_cast<std::size_t>(slots_), false) {}

    int slots() const { return slots_; }
    ChangerState state() const { return state_; }
    /// The slot the tip on the head came from (and goes back to), or -1 when the head has no tip.
    int on_head() const { return on_head_; }
    bool occupied(int slot) const { return slot >= 0 && slot < slots_ && seen_[static_cast<std::size_t>(slot)]; }
    int tips_in_rack() const {
        int n = 0;
        for (bool b : seen_) n += b ? 1 : 0;
        return n;
    }

    /// Reads every sensor twice: a sensor that does not give the same answer both times is not trusted and nothing is changed.
    RackResult scan() {
        std::vector<bool> now(static_cast<std::size_t>(slots_), false);
        for (int s = 0; s < slots_; ++s) {
            bool a = port_.present(s);
            bool b = port_.present(s);
            if (a != b) return no("sensor_unstable");
            now[static_cast<std::size_t>(s)] = a;
        }
        seen_ = now;
        return RackResult();
    }

    /// Looks again while no change was asked for: a tip that left or came to a slot by itself is a fault.
    RackResult watch() {
        if (state_ == ChangerState::Fault) return no("changer_fault");
        if (state_ != ChangerState::Idle && state_ != ChangerState::Holding) return RackResult();
        std::vector<bool> before = seen_;
        RackResult r = scan();
        if (!r.ok) return r;
        if (scanned_before_ && before != seen_) { state_ = ChangerState::Fault; return no("tip_moved"); }
        scanned_before_ = true;
        return RackResult();
    }

    /// The head goes to a slot to take the tip that is in it. The sensors must say that the slot holds one and that the head has none.
    RackResult begin_take(int slot) {
        if (state_ == ChangerState::Fault) return no("changer_fault");
        if (state_ == ChangerState::Holding) return no("tip_on_head");
        if (state_ != ChangerState::Idle) return no("busy");
        if (slot < 0 || slot >= slots_) return no("bad_slot");
        RackResult r = scan();
        if (!r.ok) return r;
        if (!seen_[static_cast<std::size_t>(slot)]) return no("slot_empty");
        pending_ = slot;
        state_ = ChangerState::Taking;
        return RackResult();
    }

    /// The head goes to a slot to put its tip back. The slot must be empty according to its sensor.
    RackResult begin_put(int slot) {
        if (state_ == ChangerState::Fault) return no("changer_fault");
        if (state_ == ChangerState::Idle) return no("no_tip_on_head");
        if (state_ != ChangerState::Holding) return no("busy");
        if (slot < 0 || slot >= slots_) return no("bad_slot");
        RackResult r = scan();
        if (!r.ok) return r;
        if (seen_[static_cast<std::size_t>(slot)]) return no("slot_busy");
        pending_ = slot;
        state_ = ChangerState::Putting;
        return RackResult();
    }

    /// After the move: a tip is taken only if its slot is now empty, and put back only if its slot now holds one. A sensor that does not agree puts the changer in a fault.
    RackResult confirm() {
        if (state_ != ChangerState::Taking && state_ != ChangerState::Putting) return no("busy");
        RackResult r = scan();
        if (!r.ok) { state_ = ChangerState::Fault; return r; }
        bool here = seen_[static_cast<std::size_t>(pending_)];
        if (state_ == ChangerState::Taking) {
            if (here) { state_ = ChangerState::Fault; return no("tip_not_taken"); }
            on_head_ = pending_;
            state_ = ChangerState::Holding;
        } else {
            if (!here) { state_ = ChangerState::Fault; return no("tip_not_put"); }
            on_head_ = -1;
            state_ = ChangerState::Idle;
        }
        pending_ = -1;
        scanned_before_ = true;
        return RackResult();
    }

    /// A person looked at the rack and the head: the fault is cleared and the state is taken from the sensors again (a tip that is on the head is not known, so the head is
    /// treated as holding none; a person takes it off).
    void release_fault() {
        if (state_ != ChangerState::Fault) return;
        state_ = ChangerState::Idle;
        on_head_ = -1;
        pending_ = -1;
        scanned_before_ = false;
    }

private:
    RackResult no(const char* why) const {
        RackResult r;
        r.ok = false;
        r.why = why;
        return r;
    }

    RackPort& port_;
    int slots_;
    std::vector<bool> seen_;
    bool scanned_before_ = false;
    ChangerState state_ = ChangerState::Idle;
    int on_head_ = -1;
    int pending_ = -1;
};

}  // namespace pnp_head
