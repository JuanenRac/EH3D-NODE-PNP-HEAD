// =============================================================================
// EH3D-NODE-PNP-HEAD - core/head_selftest_report.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// What the check of the head on itself gives back. It is apart from the check (head_selftest.hpp) so that the node can answer it on the network.
#pragma once

#include <string>
#include <vector>

namespace pnp_head {

class Node;

struct NozzleCheck {
    int nozzle = 0;
    bool ok = true;
    std::string code = "none";    // HEAD-T01 .. HEAD-T04, or none
    std::string result = "ok";    // ok, sensor_reads_vacuum_at_rest, sensor_out_of_range, valve_makes_no_vacuum, vacuum_stays_after_close, part_under_nozzle, valve_not_measurable
};

struct SelfTestReport {
    bool ran = false;             // false: it did not start, `why` says why (nothing was touched)
    std::string why = "ok";       // ok, failed, safe_state, busy, fault, stopped
    bool ok = false;              // it ran and nothing failed
    bool lights_ok = true;
    std::string lights_code = "none";
    std::vector<NozzleCheck> nozzles;
};

SelfTestReport self_test(Node& node);

}  // namespace pnp_head
