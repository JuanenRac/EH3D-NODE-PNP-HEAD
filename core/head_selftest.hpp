// =============================================================================
// EH3D-NODE-PNP-HEAD - core/head_selftest.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-PNP-HEAD - core/head_selftest.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
// The check of the head on itself at the start: for each nozzle the sensor at rest, the valve and the pump (a pick over nothing must make some vacuum, and the vacuum must fall
// again after the valve closes), and the lights (the order is taken and read back). Every failure has a code that is never reused for another meaning. It needs the nozzles free:
// a nozzle that holds a part, a head in the safe state or a nozzle that is busy stops it before anything is touched. A vacuum switch cannot measure how much vacuum a valve
// makes, so its valve is reported as not measurable. There are no end stops in this head yet, so none is checked. Everything runs on the simulator; the real thing is a bench test.
#pragma once

#include <string>
#include <vector>

#include "head_node.hpp"

namespace pnp_head {

/// The codes of the self-check, for the page of the contract and its test.
inline std::vector<const char*> all_selftest_codes() { return {"HEAD-T01", "HEAD-T02", "HEAD-T03", "HEAD-T04", "HEAD-T05"}; }

struct NozzleCheck {
    int nozzle = 0;
    bool ok = true;
    std::string code = "none";    // HEAD-T01 .. HEAD-T04, or none
    std::string result = "ok";    // ok, sensor_reads_vacuum_at_rest, sensor_out_of_range, valve_makes_no_vacuum, vacuum_stays_after_close, part_under_nozzle, valve_not_measurable
};

struct SelfTestReport {
    bool ran = false;             // false: it did not start, `why` says why (nothing was touched)
    std::string why = "ok";       // ok, safe_state, busy, fault
    bool ok = false;              // it ran and nothing failed
    bool lights_ok = true;
    std::string lights_code = "none";
    std::vector<NozzleCheck> nozzles;
};

inline SelfTestReport self_test(Node& node) {
    SelfTestReport rep;
    Head& head = node.head();
    const Settings& cfg = head.settings();
    if (head.safe()) { rep.why = "safe_state"; return rep; }
    for (int n = 1; n <= head.count(); ++n) {
        if (head.nozzle(n).phase == Phase::Fault) { rep.why = "fault"; return rep; }
        if (head.nozzle(n).phase != Phase::Idle || head.nozzle(n).valve) { rep.why = "busy"; return rep; }
    }
    rep.ran = true;
    bool all_ok = true;
    for (int n = 1; n <= head.count(); ++n) {
        NozzleCheck c;
        c.nozzle = n;
        const bool digital = cfg.sensor[n - 1] == SensorKind::Digital;
        // 1. the sensor at rest, with the valve closed
        node.wait(60);
        const Nozzle& z = head.nozzle(n);
        if (z.phase == Phase::Fault) { c.ok = false; c.code = "HEAD-T01"; c.result = "sensor_out_of_range"; }
        else if (digital ? z.level_ok : z.kpa >= cfg.selftest_min_kpa) { c.ok = false; c.code = "HEAD-T01"; c.result = "sensor_reads_vacuum_at_rest"; }
        if (!c.ok) { rep.nozzles.push_back(c); all_ok = false; continue; }
        // 2. the valve and the pump: a pick over nothing makes some vacuum and then gives up
        head.pick(n, node.now_ms());
        double top = 0.0;
        const std::uint32_t limit = static_cast<std::uint32_t>(cfg.vacuum_settle_ms) + 100;
        for (std::uint32_t t = 0; t < limit && head.nozzle(n).phase == Phase::Evacuating; t += 10) {
            node.wait(10);
            if (head.nozzle(n).kpa > top) top = head.nozzle(n).kpa;
        }
        if (head.safe()) {  // the server was lost in the middle: whatever was measured is not to be trusted, and nothing is called a failure of the valve
            rep.ok = false; rep.why = "safe_state";
            return rep;
        }
        if (head.nozzle(n).phase == Phase::Holding) {
            c.ok = false; c.code = "HEAD-T04"; c.result = "part_under_nozzle";   // the valve works, but a part is held: the check needs the nozzles free
            rep.nozzles.push_back(c);
            all_ok = false;
            continue;
        }
        if (head.nozzle(n).phase == Phase::Fault) { c.ok = false; c.code = "HEAD-T01"; c.result = "sensor_out_of_range"; }
        else if (digital) c.result = "valve_not_measurable";
        else if (top < cfg.selftest_min_kpa) { c.ok = false; c.code = "HEAD-T02"; c.result = "valve_makes_no_vacuum"; }
        // 3. the vacuum must fall once the valve is closed
        if (c.ok && !digital) {
            node.wait(static_cast<std::uint32_t>(cfg.selftest_release_ms));
            if (head.nozzle(n).kpa >= cfg.selftest_min_kpa) { c.ok = false; c.code = "HEAD-T03"; c.result = "vacuum_stays_after_close"; }
        }
        head.ack(n, node.now_ms());  // the alarm of the pick that found nothing was made by the check itself
        rep.nozzles.push_back(c);
        if (!c.ok) all_ok = false;
    }
    // 4. the lights: the order is taken and read back (nothing reads the light itself yet)
    const int up = head.light_up(), down = head.light_down();
    Result lit = head.set_light(100, 100);
    if (!lit.ok || head.light_up() != 100 || head.light_down() != 100) { rep.lights_ok = false; rep.lights_code = "HEAD-T05"; all_ok = false; }
    head.set_light(up, down);
    rep.ok = all_ok;
    rep.why = all_ok ? "ok" : "failed";
    return rep;
}

}  // namespace pnp_head
