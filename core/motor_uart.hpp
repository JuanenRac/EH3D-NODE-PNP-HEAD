// =============================================================================
// EH3D-NODE-PNP-HEAD - core/motor_uart.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The bytes that set up a stepper driver over its single-wire serial line: the 8-byte write datagram and the few registers used (the general configuration, the currents, the
// micro-steps and the stall threshold), as the public data sheet of the TMC2209 class of drivers describes them. Only writes are made: nothing is read back from the driver, so a
// driver that does not answer is not noticed. No driver has been tried.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace pnp_head {
namespace motor_uart {

constexpr std::uint8_t kSync = 0x05;
constexpr std::uint8_t kRegGconf = 0x00;
constexpr std::uint8_t kRegIholdIrun = 0x10;
constexpr std::uint8_t kRegTcoolthrs = 0x14;
constexpr std::uint8_t kRegSgthrs = 0x40;
constexpr std::uint8_t kRegChopconf = 0x6C;
constexpr int kMaxAddress = 3;  // two address pins: four drivers on one line

using Datagram = std::array<std::uint8_t, 8>;

/// The check byte of a datagram: CRC-8 with the polynomial 0x07, the bits of every byte taken from the lowest one.
inline std::uint8_t crc8(const std::uint8_t* data, std::size_t length) {
    std::uint8_t crc = 0;
    for (std::size_t i = 0; i < length; ++i) {
        std::uint8_t byte = data[i];
        for (int bit = 0; bit < 8; ++bit) {
            const bool one = ((crc >> 7) ^ (byte & 0x01)) != 0;
            crc = static_cast<std::uint8_t>(crc << 1);
            if (one) crc ^= 0x07;
            byte >>= 1;
        }
    }
    return crc;
}

/// One write of a 32-bit register of the driver at `address` (0 to 3).
inline Datagram write_datagram(std::uint8_t address, std::uint8_t reg, std::uint32_t value) {
    Datagram d{kSync, address, static_cast<std::uint8_t>(reg | 0x80), static_cast<std::uint8_t>(value >> 24), static_cast<std::uint8_t>(value >> 16),
               static_cast<std::uint8_t>(value >> 8), static_cast<std::uint8_t>(value), 0};
    d[7] = crc8(d.data(), 7);
    return d;
}

/// The micro-step field of the chopper configuration: 0 is 256 micro-steps, 8 is a full step; -1 for a number that is not a power of two from 1 to 256.
inline int mres_code(int microsteps) {
    for (int code = 0; code <= 8; ++code)
        if (microsteps == (256 >> code)) return code;
    return -1;
}

/// The writes that set one driver: the serial line in charge of the micro-steps, the micro-steps, the currents (percent of the full scale, the holding current half of the
/// running one) and the stall threshold. With a stall threshold, TCOOLTHRS is written too: the driver warns of a stall only while TSTEP is not above it, and it starts at 0 (never).
inline std::vector<Datagram> driver_setup(std::uint8_t address, int microsteps, int current_pct, int stall_threshold, std::uint32_t tcoolthrs = 0xFFFFFu) {
    const int code = mres_code(microsteps) < 0 ? mres_code(16) : mres_code(microsteps);
    const int pct = current_pct < 1 ? 1 : (current_pct > 100 ? 100 : current_pct);
    const std::uint32_t run = static_cast<std::uint32_t>((pct * 31 + 50) / 100);
    const std::uint32_t hold = run / 2;
    const std::uint32_t gconf = (1u << 6) | (1u << 7);                                     // the serial line is used; the micro-steps come from the register
    const std::uint32_t chopconf = 0x10000053u | (static_cast<std::uint32_t>(code) << 24);  // the reset value with the micro-step field
    std::vector<Datagram> out = {write_datagram(address, kRegGconf, gconf), write_datagram(address, kRegChopconf, chopconf),
                                 write_datagram(address, kRegIholdIrun, hold | (run << 8) | (8u << 16)),
                                 write_datagram(address, kRegSgthrs, static_cast<std::uint32_t>(stall_threshold < 0 ? 0 : (stall_threshold > 255 ? 255 : stall_threshold)))};
    if (stall_threshold > 0) out.push_back(write_datagram(address, kRegTcoolthrs, tcoolthrs & 0xFFFFFu));
    return out;
}

}  // namespace motor_uart
}  // namespace pnp_head
