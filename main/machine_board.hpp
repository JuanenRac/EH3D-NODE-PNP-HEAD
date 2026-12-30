// =============================================================================
// EH3D-NODE-PNP-HEAD - main/machine_board.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The machine part on the ESP32-S3: the pins of core/head_machine.hpp on the chip and the port of the machine. Nothing here has run on a board.
#pragma once

#include "core/head_machine.hpp"
#include "core/node_config.hpp"

namespace eh3d::machine {

// Starts the task of the machine when the settings switch it on and their text has no problem; else says why in the log and touches no pin.
void start(const config::Settings& settings);

// What the web panel reads of the parked nozzles and asks of the task of the machine (running stays false while the machine part is off).
pnp_head::ParkedBox& parked_box();

}  // namespace eh3d::machine
