// =============================================================================
// EH3D-NODE-PNP-HEAD - core/head_dispenser.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-PNP-HEAD - core/head_dispenser.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
// A generic profile for a paste dispenser, on one of the generic actuators of the head: a pulse of a set width at a set pressure, then the pump stays off for the pull back of the
// paste, and a priming that runs the pump for a set time. There is no dispenser until a person names its actuator (`dispenser_actuator`, 0 by default), the safe state of the head ends
// whatever is running, one pulse at a time, and nothing is driven here: the firmware reads the level of the actuator. The decision about paste is open: this is a profile for a
// simulator, and no dispenser has been tried.
#pragma once

#include <cstdint>

#include "head_actuators.hpp"

namespace pnp_head {

enum class DispenserPhase { Idle, Pulsing, Retracting, Priming };

struct DispenserResult {
    bool ok = true;
    const char* why = "ok";
};

class Dispenser {
public:
    Dispenser(const Settings& s, Actuators& pump) : cfg_(s), pump_(pump) {}

    /// There is a dispenser: its actuator was named and exists.
    bool configured() const { return cfg_.dispenser_actuator > 0 && pump_.configured(cfg_.dispenser_actuator); }
    DispenserPhase phase() const { return phase_; }
    bool busy() const { return phase_ != DispenserPhase::Idle; }
    /// How many pulses were started since the start.
    std::uint32_t pulses() const { return pulses_; }

    /// One pulse of the width and the pressure of the settings. Refused with nothing started when there is no dispenser, the head is safe, the pump timed out or the dispenser is busy
    /// (a pulse never starts during the pull back of the one before).
    DispenserResult pulse(std::uint32_t now_ms) {
        DispenserResult r = may_start();
        if (!r.ok) return r;
        const int pct = percent();
        const ActuatorResult a = pump_.set(cfg_.dispenser_actuator, pct, now_ms);
        if (!a.ok) return {false, a.why};
        phase_ = DispenserPhase::Pulsing;
        until_ms_ = now_ms + static_cast<std::uint32_t>(cfg_.dispenser_pulse_ms);
        ++pulses_;
        return {};
    }

    /// The priming: the pump runs for `dispenser_prime_ms` at the pressure of the settings. A priming of 0 ms is no priming: it is refused.
    DispenserResult prime(std::uint32_t now_ms) {
        DispenserResult r = may_start();
        if (!r.ok) return r;
        if (cfg_.dispenser_prime_ms <= 0) return {false, "no_priming"};
        const ActuatorResult a = pump_.set(cfg_.dispenser_actuator, percent(), now_ms);
        if (!a.ok) return {false, a.why};
        phase_ = DispenserPhase::Priming;
        until_ms_ = now_ms + static_cast<std::uint32_t>(cfg_.dispenser_prime_ms);
        return {};
    }

    /// Stops whatever is running at once (the pump goes off and there is no pull back wait: a person asked).
    void stop() {
        if (configured()) pump_.set(cfg_.dispenser_actuator, 0, 0);
        phase_ = DispenserPhase::Idle;
    }

    /// Time moves on: a pulse or a priming ends when its time is up, the pull back follows a pulse, and the safe state of the head ends everything.
    void tick(std::uint32_t now_ms) {
        if (phase_ == DispenserPhase::Idle) return;
        if (!configured()) { phase_ = DispenserPhase::Idle; return; }
        // the pump that was on longer than its limit was already switched off by its actuator, which keeps refusing it until a person stops it: the dispenser only lets go
        if (pump_.timed_out(cfg_.dispenser_actuator)) { phase_ = DispenserPhase::Idle; return; }
        if (pump_.safe()) { stop(); return; }
        if (static_cast<std::int32_t>(now_ms - until_ms_) < 0) return;
        switch (phase_) {
            case DispenserPhase::Pulsing:
                pump_.set(cfg_.dispenser_actuator, 0, now_ms);
                if (cfg_.dispenser_retract_ms > 0) {
                    phase_ = DispenserPhase::Retracting;
                    until_ms_ = now_ms + static_cast<std::uint32_t>(cfg_.dispenser_retract_ms);
                } else {
                    phase_ = DispenserPhase::Idle;
                }
                break;
            case DispenserPhase::Priming:
                pump_.set(cfg_.dispenser_actuator, 0, now_ms);
                phase_ = DispenserPhase::Idle;
                break;
            case DispenserPhase::Retracting:
                phase_ = DispenserPhase::Idle;
                break;
            case DispenserPhase::Idle:
                break;
        }
    }

private:
    DispenserResult may_start() const {
        if (!configured()) return {false, "not_configured"};
        if (pump_.safe()) return {false, "safe_state"};
        if (pump_.timed_out(cfg_.dispenser_actuator)) return {false, "timed_out"};
        if (busy()) return {false, "busy"};
        return {};
    }
    /// The duty of a pulse: an on-off pump takes 100, a PWM pump the pressure of the settings.
    int percent() const { return pump_.mode(cfg_.dispenser_actuator) == ActuatorMode::OnOff ? 100 : cfg_.dispenser_pressure_pct; }

    Settings cfg_;
    Actuators& pump_;
    DispenserPhase phase_ = DispenserPhase::Idle;
    std::uint32_t until_ms_ = 0;
    std::uint32_t pulses_ = 0;
};

}  // namespace pnp_head
