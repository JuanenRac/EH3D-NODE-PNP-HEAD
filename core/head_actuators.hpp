// =============================================================================
// EH3D-NODE-PNP-HEAD - core/head_actuators.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-PNP-HEAD - core/head_actuators.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
// Generic actuators for whatever else a head has (a clamp, a fan, a lamp): each one sits on a pin named in the settings, is on or off or has a duty cycle, can be inverted and
// has a longest time it may stay on. Nothing exists until a pin is named, every actuator starts off, the safe state of the head switches all of them off, and one that stays on
// longer than its limit is switched off and refuses to start again until it is told to stop. No pin is driven here: the firmware reads `level(n)` and drives the pin.
#pragma once

#include <cstdint>

#include "head_config.hpp"

namespace pnp_head {

struct ActuatorResult {
    bool ok = true;
    const char* why = "ok";
};

class Actuators {
public:
    explicit Actuators(const Settings& s) : cfg_(s) {}

    /// The actuator exists: a pin was named for it.
    bool configured(int n) const { return valid(n) && cfg_.actuator[n - 1].pin >= 0; }
    int pin(int n) const { return configured(n) ? cfg_.actuator[n - 1].pin : -1; }
    /// How the actuator is driven (on or off for one that does not exist).
    ActuatorMode mode(int n) const { return valid(n) ? cfg_.actuator[n - 1].mode : ActuatorMode::OnOff; }
    /// The state the order asked for, from 0 (off) to 100.
    int percent(int n) const { return valid(n) ? st_[n - 1].percent : 0; }
    bool on(int n) const { return percent(n) > 0; }
    bool timed_out(int n) const { return valid(n) && st_[n - 1].timed_out; }
    /// The duty the pin must have, from 0 to 100 (100 for "on" of an on-off actuator), with the inversion applied: an inverted actuator has the pin high when it is off.
    int level(int n) const {
        if (!configured(n)) return 0;
        const int p = st_[n - 1].percent;
        return cfg_.actuator[n - 1].inverted ? 100 - p : p;
    }
    bool safe() const { return safe_; }

    /// Sets the actuator: 0 or 100 for an on-off one, 0 to 100 for a PWM one. Refused in the safe state and after a time-out, except to switch off.
    ActuatorResult set(int n, int percent, std::uint32_t now_ms) {
        if (!valid(n)) return {false, "bad_actuator"};
        if (!configured(n)) return {false, "not_configured"};
        if (percent < 0 || percent > 100) return {false, "out_of_range"};
        if (cfg_.actuator[n - 1].mode == ActuatorMode::OnOff && percent != 0 && percent != 100) return {false, "bad_argument"};
        State& s = st_[n - 1];
        if (percent == 0) { s.percent = 0; s.timed_out = false; return {}; }  // switching off is always accepted
        if (safe_) return {false, "safe_state"};
        if (s.timed_out) return {false, "timed_out"};
        if (s.percent == 0) s.since_ms = now_ms;
        s.percent = percent;
        return {};
    }

    /// The safe state of the head: everything goes off (and stays refused until the head is released).
    void enter_safe() {
        safe_ = true;
        for (State& s : st_) s.percent = 0;
    }
    void leave_safe() { safe_ = false; }

    /// Time moves on: an actuator that has been on for longer than its limit is switched off.
    void tick(std::uint32_t now_ms) {
        for (int i = 0; i < kMaxActuators; ++i) {
            State& s = st_[i];
            if (s.percent > 0 && now_ms - s.since_ms >= static_cast<std::uint32_t>(cfg_.actuator[i].max_on_s) * 1000u) { s.percent = 0; s.timed_out = true; }
        }
    }

private:
    struct State {
        int percent = 0;
        bool timed_out = false;
        std::uint32_t since_ms = 0;
    };
    static bool valid(int n) { return n >= 1 && n <= kMaxActuators; }

    Settings cfg_;
    State st_[kMaxActuators];
    bool safe_ = false;
};

}  // namespace pnp_head
