// =============================================================================
// EH3D-NODE-PNP-HEAD - core/head_machine.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The machine part of the firmware, without the chip: which pin does what (settings, none named at the start), and the loop that joins the rules of the node to the pins of a
// board. The board gives a BoardPort (main/machine_board.cpp on the ESP32-S3, core/head_twin.hpp on a computer). The conservative rules:
//   - the machine part is off until a person switches it on, and a settings text with any problem drives nothing at all;
//   - a pin that the board or the chip uses, a boot or strapping pin, or a pin named twice is refused;
//   - an order whose hardware has no pin is refused (`not_wired`, `no_motor`), never answered as done;
//   - a motor is driven only when a person declares that the nozzles are at the top (and the rotation at zero) at power-up: there is no homing yet;
//   - that declaration does not survive a start: after every one (power, reset, watchdog, update) the drivers stay released and nothing that depends on the height is
//     allowed until a person confirms the parked nozzles again (`POST /api/parked`);
//   - the line of the lifted nozzles stays at its inactive level unless every Z motor is driven.
// Nothing here has run on a board.
#pragma once

#include <cstdio>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "board.hpp"
#include "head_firmware.hpp"
#include "motor_uart.hpp"

namespace pnp_head {

constexpr std::uint16_t kDefaultMachinePort = 8080;  // the panel of the node owns 80 and 443
constexpr std::size_t kMaxMachineText = 4096;
constexpr int kMaxStepsPerSecond = 4000;             // the board gives at most one step every 200 microseconds to each motor
constexpr long kMaxStepsPerApply = 64;

struct NozzlePins {
    int valve = -1, blow = -1, sensor = -1;
    int z_step = -1, z_dir = -1, r_step = -1, r_dir = -1;
    int z_uart_addr = -1, r_uart_addr = -1;  // 0..3: the address of the driver on the serial line; -1: the driver is not set over it
    bool z_invert = false, r_invert = false;
};

struct MachinePins {
    int pump = -1, light_up = -1, light_down = -1;
    int motor_enable = -1, motor_diag = -1, uart_tx = -1;
    NozzlePins nozzle[kMaxNozzles];
    bool motor_enable_active_low = true;
    bool motors_start_parked = false;  // a person says: at power-up the nozzles are at z_max_mm and the rotations at zero
    int motor_uart_baud = 115200;
    int motor_current_pct = 30;
    int motor_microsteps = 16;
    int motor_stall_threshold = 0;
    int motor_stall_tcoolthrs = 0xFFFFF;  // the stall warning works while TSTEP is not above this (20 bits); written only with a threshold
    double z_steps_per_mm = 80.0;
    double rot_steps_per_deg = 8.889;
};

struct MachineSetup {
    Settings head;
    MachinePins pins;
    std::vector<Problem> problems;
    bool ok() const { return problems.empty(); }
};

namespace detail {

inline bool nozzle_key(const std::string& key, const char* prefix, int& index) {
    const std::string head = prefix;
    if (key.size() != head.size() + 1 || key.compare(0, head.size(), head) != 0) return false;
    const char c = key[head.size()];
    if (c < '1' || c > '0' + kMaxNozzles) return false;
    index = c - '1';
    return true;
}

/// Reads one key of the machine part. False when the key is not one of them.
inline bool machine_key(const std::string& key, const std::string& v, MachinePins& p, std::vector<Problem>& out) {
    auto pin = [&](int& target) { long long n = 0; if (cfg::parse_int(v, -1, kMaxPin, n)) target = static_cast<int>(n); else out.push_back({key, "out_of_range"}); };
    auto addr = [&](int& target) { long long n = 0; if (cfg::parse_int(v, -1, motor_uart::kMaxAddress, n)) target = static_cast<int>(n); else out.push_back({key, "out_of_range"}); };
    int i = 0;
    if (key == "pin_pump") pin(p.pump);
    else if (key == "pin_light_up") pin(p.light_up);
    else if (key == "pin_light_down") pin(p.light_down);
    else if (key == "pin_motor_enable") pin(p.motor_enable);
    else if (key == "pin_motor_diag") pin(p.motor_diag);
    else if (key == "pin_uart_tx") pin(p.uart_tx);
    else if (nozzle_key(key, "pin_valve_", i)) pin(p.nozzle[i].valve);
    else if (nozzle_key(key, "pin_blow_", i)) pin(p.nozzle[i].blow);
    else if (nozzle_key(key, "pin_sensor_", i)) pin(p.nozzle[i].sensor);
    else if (nozzle_key(key, "pin_z_step_", i)) pin(p.nozzle[i].z_step);
    else if (nozzle_key(key, "pin_z_dir_", i)) pin(p.nozzle[i].z_dir);
    else if (nozzle_key(key, "pin_r_step_", i)) pin(p.nozzle[i].r_step);
    else if (nozzle_key(key, "pin_r_dir_", i)) pin(p.nozzle[i].r_dir);
    else if (nozzle_key(key, "z_uart_addr_", i)) addr(p.nozzle[i].z_uart_addr);
    else if (nozzle_key(key, "r_uart_addr_", i)) addr(p.nozzle[i].r_uart_addr);
    else if (nozzle_key(key, "z_invert_", i)) set_bool(key, v, p.nozzle[i].z_invert, out);
    else if (nozzle_key(key, "r_invert_", i)) set_bool(key, v, p.nozzle[i].r_invert, out);
    else if (key == "motor_enable_active_low") set_bool(key, v, p.motor_enable_active_low, out);
    else if (key == "motors_start_parked") set_bool(key, v, p.motors_start_parked, out);
    else if (key == "motor_uart_baud") set_int(key, v, 9600, 500000, p.motor_uart_baud, out);
    else if (key == "motor_current_pct") set_int(key, v, 1, 80, p.motor_current_pct, out);
    else if (key == "motor_microsteps") { long long n = 0; if (cfg::parse_int(v, 1, 256, n) && motor_uart::mres_code(static_cast<int>(n)) >= 0) p.motor_microsteps = static_cast<int>(n); else out.push_back({key, "bad_value"}); }
    else if (key == "motor_stall_threshold") set_int(key, v, 0, 255, p.motor_stall_threshold, out);
    else if (key == "motor_stall_tcoolthrs") set_int(key, v, 1, 0xFFFFF, p.motor_stall_tcoolthrs, out);
    else if (key == "z_steps_per_mm") set_double(key, v, 1, 2000, p.z_steps_per_mm, out);
    else if (key == "rot_steps_per_deg") set_double(key, v, 0.1, 200, p.rot_steps_per_deg, out);
    else return false;
    return true;
}

}  // namespace detail

inline bool z_motor_wired(const MachinePins& p, int n) { return p.motor_enable >= 0 && p.nozzle[n - 1].z_step >= 0 && p.nozzle[n - 1].z_dir >= 0; }
inline bool r_motor_wired(const MachinePins& p, int n) { return p.motor_enable >= 0 && p.nozzle[n - 1].r_step >= 0 && p.nozzle[n - 1].r_dir >= 0; }
inline bool z_motor_live(const MachinePins& p, int n) { return p.motors_start_parked && z_motor_wired(p, n); }
inline bool r_motor_live(const MachinePins& p, int n) { return p.motors_start_parked && r_motor_wired(p, n); }
inline bool vacuum_wired(const MachinePins& p, int n) { return p.pump >= 0 && p.nozzle[n - 1].valve >= 0 && p.nozzle[n - 1].sensor >= 0; }

/// Every pin that the settings name, with the key that names it.
inline std::vector<std::pair<std::string, int>> named_pins(const Settings& s, const MachinePins& p) {
    std::vector<std::pair<std::string, int>> out;
    auto add = [&](const std::string& key, int pin) { if (pin >= 0) out.emplace_back(key, pin); };
    add("pin_pump", p.pump);
    add("pin_light_up", p.light_up);
    add("pin_light_down", p.light_down);
    add("pin_motor_enable", p.motor_enable);
    add("pin_motor_diag", p.motor_diag);
    add("pin_uart_tx", p.uart_tx);
    for (int i = 0; i < kMaxNozzles; ++i) {
        const std::string n = std::to_string(i + 1);
        const NozzlePins& z = p.nozzle[i];
        add("pin_valve_" + n, z.valve);
        add("pin_blow_" + n, z.blow);
        add("pin_sensor_" + n, z.sensor);
        add("pin_z_step_" + n, z.z_step);
        add("pin_z_dir_" + n, z.z_dir);
        add("pin_r_step_" + n, z.r_step);
        add("pin_r_dir_" + n, z.r_dir);
    }
    for (int i = 0; i < kMaxActuators; ++i) add("actuator_" + std::to_string(i + 1) + "_pin", s.actuator[i].pin);
    add("xy_clear_pin", s.xy_clear_pin);
    if (s.stop_input == StopMode::Nc) add("stop_pin", s.stop_pin);
    return out;
}

/// A pin that the machine may be given on this board: not one of the flash, the PSRAM, the USB or the Ethernet, and not a boot or strapping pin.
inline bool machine_pin_allowed(int pin) {
    const eh3d::board::PinInfo info = eh3d::board::pin_info(pin);
    const std::string note = info.note;
    return info.use != eh3d::board::PinUse::kReserved && note != "boot" && note != "strapping";
}

/// Reads the text of the machine settings (the lines of head.cfg plus the pins) and the token, which is kept apart. Any problem means that nothing may be driven.
inline MachineSetup load_machine(const std::string& text, const std::string& token) {
    MachineSetup m;
    m.head.port = kDefaultMachinePort;
    if (text.size() > kMaxMachineText) { m.problems.push_back({"config", "out_of_range"}); return m; }
    std::string rest;
    std::size_t pos = 0;
    while (pos <= text.size()) {
        std::size_t end = text.find('\n', pos);
        if (end == std::string::npos) end = text.size();
        const std::string line = text.substr(pos, end - pos);
        std::string key, v;
        if (!cfg::split_line(line, key, v)) {
            const std::string t = cfg::trim(line);
            if (!t.empty() && t[0] != '#') m.problems.push_back({"config", "bad_value"});  // a line that is neither a setting nor a comment
        } else if (key == "token") {
            m.problems.push_back({"token", "bad_value"});  // the token has its own write-only field
        } else if (!detail::machine_key(key, v, m.pins, m.problems)) {
            rest += line + "\n";
        }
        pos = end + 1;
    }
    for (const Problem& p : parse_settings(rest, m.head)) m.problems.push_back(p);
    if (token.size() < kMinTokenLength || token.size() > 64) m.problems.push_back({"token", "out_of_range"});
    else m.head.token = token;
    if (m.head.port == 80 || m.head.port == 443) m.problems.push_back({"port", "out_of_range"});

    std::vector<std::pair<std::string, int>> seen;
    for (const std::pair<std::string, int>& pin : named_pins(m.head, m.pins)) {
        if (!machine_pin_allowed(pin.second)) m.problems.push_back({pin.first, "bad_value"});
        for (const std::pair<std::string, int>& other : seen)
            if (other.second == pin.second) { m.problems.push_back({pin.first, "out_of_range"}); break; }
        seen.push_back(pin);
    }
    // a threshold with no pin that says the stall, or no line to write it, protects nothing: refused rather than believed
    if (m.pins.motor_stall_threshold > 0 && (m.pins.motor_diag < 0 || m.pins.uart_tx < 0)) m.problems.push_back({"motor_stall_threshold", "bad_value"});
    bool used_addr[motor_uart::kMaxAddress + 1] = {false, false, false, false};
    for (int n = 1; n <= kMaxNozzles; ++n) {
        const NozzlePins& z = m.pins.nozzle[n - 1];
        const std::string number = std::to_string(n);
        // an analog sensor needs a pin of the first converter (GPIO 1 to 10; the second one is taken by the Wi-Fi)
        if (z.sensor >= 0 && m.head.sensor[n - 1] == SensorKind::Analog && (z.sensor < 1 || z.sensor > 10)) m.problems.push_back({"pin_sensor_" + number, "bad_value"});
        const std::pair<const char*, int> addrs[] = {{"z_uart_addr_", z.z_uart_addr}, {"r_uart_addr_", z.r_uart_addr}};
        for (const std::pair<const char*, int>& a : addrs) {
            if (a.second < 0) continue;
            if (m.pins.uart_tx < 0 || used_addr[a.second]) m.problems.push_back({a.first + number, "out_of_range"});
            used_addr[a.second] = true;
        }
        if (n > m.head.nozzles) continue;
        if (z_motor_wired(m.pins, n) && m.head.z_speed_mm_s * m.pins.z_steps_per_mm > kMaxStepsPerSecond) m.problems.push_back({"z_speed_mm_s", "out_of_range"});
        if (r_motor_wired(m.pins, n) && m.head.rot_speed_deg_s * m.pins.rot_steps_per_deg > kMaxStepsPerSecond) m.problems.push_back({"rot_speed_deg_s", "out_of_range"});
    }
    return m;
}

// ----------------------------------------------------------------------------- the pins of a board

/// What the machine needs from the chip. Every pin number here has been checked by load_machine.
class BoardPort {
public:
    virtual ~BoardPort() = default;
    virtual std::uint32_t now_ms() const = 0;
    virtual void sleep_ms(std::uint32_t ms) = 0;
    virtual void setup_output(int pin, bool level_high) = 0;  // the level is set before the pin drives
    virtual void setup_pwm(int pin, int pct) = 0;
    virtual void setup_input(int pin, bool pull_up) = 0;
    virtual void write_digital(int pin, bool level_high) = 0;
    virtual bool read_digital(int pin) = 0;  // of an output too: the level of the pad
    virtual void write_pwm(int pin, int pct) = 0;
    virtual double read_analog(int pin) = 0;  // 0..4095
    virtual void pulse_steps(int step_pin, int dir_pin, bool forward, long count) = 0;  // queued; at most one step every 200 us
    virtual void uart_begin(int tx_pin, int baud) = 0;
    virtual void uart_write(const std::uint8_t* data, std::size_t length) = 0;
    /// Hands each request that has arrived on the machine port to `answer` (the raw bytes and the source address) and sends back what it gives.
    virtual void serve(const std::function<std::string(const std::string&, std::uint32_t)>& answer) = 0;
    /// What is kept through a restart: 0 nothing, 1 the safe state, 2 the latched physical stop.
    virtual int load_held() = 0;
    virtual void save_held(int code) = 0;
    /// The text of the calibrations of the sensors, kept through a restart ("" when there is none). A board that keeps nothing loses them at a restart.
    virtual std::string load_calibration() { return std::string(); }
    virtual void save_calibration(const std::string&) {}
    /// Called while a long order makes the task of the machine wait, so that a watchdog of the board does not take it for a task that hangs.
    virtual void alive() {}
};

/// The duty of a 10-bit PWM for a percentage: 100 % is 1024, the output always on (1023 leaves a short low pulse in every period).
inline std::uint32_t pwm_duty(int pct) {
    if (pct <= 0) return 0;
    return pct >= 100 ? 1024u : static_cast<std::uint32_t>(pct) * 1024u / 100u;
}

/// Whether a restart still has to wait: the machine part is busy (a held part, a move, the pump) and the longest wait is not over (0: no limit).
inline bool restart_must_wait(bool busy, std::uint32_t waited_ms, std::uint32_t longest_ms) { return busy && (longest_ms == 0 || waited_ms < longest_ms); }

/// What another task (the web panel) may see of the parked nozzles, and how it asks to confirm them. Only the task of the machine touches the head.
struct ParkedBox {
    enum : int { kIdle, kAsked, kTaken, kDone };
    std::atomic<bool> running{false};  // the task of the machine has taken a turn
    std::atomic<bool> motors{false};   // the head has motors that are driven, so a start needs the confirmation
    std::atomic<bool> parked{true};
    std::atomic<bool> latched{false};  // a physical stop holds the node
    std::atomic<bool> accepted{false};
    std::atomic<bool> motor_fault{false};
    std::atomic<bool> busy{false};     // a part is held, something moves or the pump runs: a restart would drop or lose it
    std::atomic<int> state{kIdle};

    /// Called by the task of the machine, once in each turn.
    void serve(Head& head, bool motors_driven) {
        int asked = kAsked;
        const bool taken = state.compare_exchange_strong(asked, kTaken);
        if (taken) accepted = head.confirm_parked().ok;
        motors = motors_driven;
        parked = head.parked();
        motor_fault = head.motor_fault();
        latched = head.stop_latched();
        running = true;
        if (taken) state = kDone;
    }
};

struct PanelAnswer {
    int status;
    const char* error;  // "" when it was done
};

/// A person at the panel says that the nozzles are at the top and the rotations at zero. `pause` lets 10 ms pass. A request that the machine task has not taken in
/// `turns` pauses is withdrawn: it is never carried out later, when the person may no longer be looking at the head.
template <class Pause>
PanelAnswer confirm_parked_from_panel(ParkedBox& box, bool confirmed, Pause pause, int turns = 200) {
    if (!confirmed) return {422, "not_confirmed"};
    if (!box.running) return {409, "machine_off"};
    int expected = ParkedBox::kIdle;
    if (!box.state.compare_exchange_strong(expected, ParkedBox::kAsked)) return {409, "busy"};
    for (int i = 0; i < turns && box.state != ParkedBox::kDone; ++i) pause();
    expected = ParkedBox::kAsked;
    if (box.state.compare_exchange_strong(expected, ParkedBox::kIdle)) return {409, "busy"};
    while (box.state != ParkedBox::kDone) pause();
    const bool accepted = box.accepted;
    box.state = ParkedBox::kIdle;
    return accepted ? PanelAnswer{200, ""} : PanelAnswer{409, box.motor_fault ? "motor_fault" : "safe_state"};
}

/// The rules of the node joined to the pins of a board. Make it only from a MachineSetup that is ok().
class Machine : public Io {
public:
    Machine(BoardPort& board, const MachineSetup& setup)
        : board_(board), setup_(setup), outputs_port_(board), bank_(outputs_port_), node_(setup_.head, *this) {
        node_.set_gate([this](const Request& r) { return refusal(r); });
        node_.set_blind_nozzles([this] { return blind_nozzles(); });
        for (int n = 1; n <= kMaxNozzles; ++n) {
            z_at_[n - 1] = std::lround(setup_.head.z_max_mm * setup_.pins.z_steps_per_mm);  // parked at the top, as a person declared
            r_at_[n - 1] = 0;
        }
        if (any_motor_live()) node_.head().forget_position();
    }

    void attach(ParkedBox* box) { box_ = box; }
    Node& node() { return node_; }
    const Node& node() const { return node_; }
    bool motor_fault() const { return motor_fault_; }
    /// A part is held or being taken or let go, a valve is open, a nozzle or the dispenser is working, or the pump runs.
    bool busy() const {
        const Head& head = node_.head();
        if (head.pump() || node_.dispenser().busy()) return true;
        for (int n = 1; n <= setup_.head.nozzles; ++n) {
            const Nozzle& z = head.nozzle(n);
            if (z.phase == Phase::Evacuating || z.phase == Phase::Holding || z.phase == Phase::Releasing || z.valve || z.blow) return true;
            if (std::fabs(z.z - z.z_target) > 1e-9 || std::fabs(z.a - z.a_target) > 1e-9) return true;
        }
        return false;
    }
    unsigned long output_faults() const { return bank_.faults(); }

    /// Puts every named pin in its inactive state, sets the drivers of the motors and starts the node.
    void begin() {
        const MachinePins& p = setup_.pins;
        const Settings& s = setup_.head;
        if (p.pump >= 0) board_.setup_output(p.pump, false);
        for (int n = 1; n <= s.nozzles; ++n) {
            const NozzlePins& z = p.nozzle[n - 1];
            if (z.valve >= 0) board_.setup_output(z.valve, false);
            if (z.blow >= 0) board_.setup_output(z.blow, false);
            if (z.sensor >= 0 && s.sensor[n - 1] == SensorKind::Digital) board_.setup_input(z.sensor, false);
            if (z_motor_live(p, n)) { board_.setup_output(z.z_step, false); board_.setup_output(z.z_dir, false); }
            if (r_motor_live(p, n)) { board_.setup_output(z.r_step, false); board_.setup_output(z.r_dir, false); }
        }
        if (p.light_up >= 0) board_.setup_pwm(p.light_up, 0);
        if (p.light_down >= 0) board_.setup_pwm(p.light_down, 0);
        for (int i = 0; i < kMaxActuators; ++i) {
            const ActuatorCfg& a = s.actuator[i];
            if (a.pin < 0) continue;
            if (a.mode == ActuatorMode::Pwm) board_.setup_pwm(a.pin, a.inverted ? 100 : 0);
            else board_.setup_output(a.pin, a.inverted);
        }
        if (s.xy_clear_pin >= 0) board_.setup_output(s.xy_clear_pin, !s.xy_clear_active_high);
        if (s.stop_input == StopMode::Nc && s.stop_pin >= 0) board_.setup_input(s.stop_pin, true);
        if (p.motor_diag >= 0) board_.setup_input(p.motor_diag, false);
        if (p.motor_enable >= 0) board_.setup_output(p.motor_enable, p.motor_enable_active_low);  // disabled
        if (any_motor_live()) {
            if (p.uart_tx >= 0) {
                board_.uart_begin(p.uart_tx, p.motor_uart_baud);
                for (int n = 1; n <= s.nozzles; ++n) {
                    if (z_motor_live(p, n)) set_driver(p.nozzle[n - 1].z_uart_addr);
                    if (r_motor_live(p, n)) set_driver(p.nozzle[n - 1].r_uart_addr);
                }
            }
        }
        held_saved_ = board_.load_held();
        if (held_saved_ != 0) node_.head().restore_held(held_saved_ == 2);
        restore_calibration();
        node_.start();
        apply();
    }

    /// One turn of the loop of the firmware: what arrived is answered, then 10 ms pass.
    void run_once() {
        serve_pending();
        if (box_) box_->serve(node_.head(), any_motor_live());
        node_.step(10);
        apply();
    }

    std::uint32_t now_ms() const override { return board_.now_ms(); }
    void wait(std::uint32_t ms) override {
        apply();  // what the last tick decided reaches the pins before the time passes
        board_.alive();  // a long order waits inside one turn of the task
        board_.sleep_ms(ms);
    }
    void listen() override { serve_pending(); }
    bool read_stop_level(int pin) override { return board_.read_digital(pin); }
    void read_raw(double* raw, int n) override {
        for (int i = 0; i < n; ++i) {
            const int pin = setup_.pins.nozzle[i].sensor;
            if (pin < 0) { raw[i] = 0.0; continue; }
            if (setup_.head.sensor[i] == SensorKind::Digital) { raw[i] = board_.read_digital(pin) ? 1.0 : 0.0; continue; }
            AnalogIn in(board_);
            raw[i] = read_median(in, pin, 5);
        }
    }

    /// The nozzles whose height nobody can answer for: no live height motor, or every one of them after a motor fault.
    std::string blind_nozzles() const {
        std::string out;
        for (int i = 1; i <= setup_.head.nozzles; ++i) {
            if (!motor_fault_ && z_motor_live(setup_.pins, i)) continue;
            if (!out.empty()) out += ",";
            out += std::to_string(i);
        }
        return out;
    }

    /// Why an order is not carried out because of what is wired ("" when it may be).
    const char* refusal(const Request& r) const {
        const MachinePins& p = setup_.pins;
        const int count = setup_.head.nozzles;
        long long v = 0;
        const int n = cfg::parse_int(query_value(r.query, "n"), 1, count, v) ? static_cast<int>(v) : 0;
        if (r.path == "/api/z" && n > 0) return motor_fault_ ? "motor_fault" : (z_motor_live(p, n) ? "" : "no_motor");
        if (r.path == "/api/rotate" && n > 0) return motor_fault_ ? "motor_fault" : (r_motor_live(p, n) ? "" : "no_motor");
        if (r.path == "/api/xy" && query_value(r.query, "moving") == "1") {
            if (motor_fault_) return "motor_fault";
            for (int i = 1; i <= count; ++i)
                if (!z_motor_live(p, i)) return "no_motor";
        }
        // a nozzle with no height motor of its own cannot be brought down to the release height: it would take a part it can never let go
        if (r.path == "/api/nozzle/pick" && n > 0) return !vacuum_wired(p, n) ? "not_wired" : (z_motor_live(p, n) ? "" : "no_motor");
        if (r.path == "/api/nozzle/place" && n > 0) return vacuum_wired(p, n) && p.nozzle[n - 1].blow >= 0 ? "" : "not_wired";
        if (r.path == "/api/nozzle/blow" && n > 0) return p.nozzle[n - 1].blow >= 0 ? "" : "not_wired";
        if (r.path == "/api/vacuum/calibrate" && n > 0) return p.nozzle[n - 1].sensor >= 0 ? "" : "not_wired";
        if (r.path == "/api/selftest") {   // the check opens every valve and runs the pump, so it needs the whole vacuum of every nozzle
            for (int i = 1; i <= count; ++i)
                if (!vacuum_wired(p, i)) return "not_wired";
        }
        if (r.path == "/api/light") {
            const std::string up = query_value(r.query, "up"), down = query_value(r.query, "down");
            if ((p.light_up < 0 && !up.empty() && up != "0") || (p.light_down < 0 && !down.empty() && down != "0")) return "not_wired";
        }
        return "";
    }

private:
    class Outputs : public OutputPort {
    public:
        explicit Outputs(BoardPort& b) : b_(b) {}
        void write(int pin, int level_pct) override { b_.write_digital(pin, level_pct > 0); }
        int read_back(int pin) override { return b_.read_digital(pin) ? 100 : 0; }
    private:
        BoardPort& b_;
    };
    class AnalogIn : public InputPort {
    public:
        explicit AnalogIn(BoardPort& b) : b_(b) {}
        double read_raw(int pin) override { return b_.read_analog(pin); }
    private:
        BoardPort& b_;
    };

    bool any_motor_live() const {
        for (int n = 1; n <= setup_.head.nozzles; ++n)
            if (z_motor_live(setup_.pins, n) || r_motor_live(setup_.pins, n)) return true;
        return false;
    }

    void set_driver(int address) {
        if (address < 0) return;
        const MachinePins& p = setup_.pins;
        for (const motor_uart::Datagram& d : motor_uart::driver_setup(static_cast<std::uint8_t>(address), p.motor_microsteps, p.motor_current_pct, p.motor_stall_threshold, static_cast<std::uint32_t>(p.motor_stall_tcoolthrs)))
            board_.uart_write(d.data(), d.size());
    }

    void serve_pending() {
        board_.serve([this](const std::string& raw, std::uint32_t source) { return serve_http(node_, raw, source); });
    }

    void drive(int pin, bool on) {
        if (pin >= 0) bank_.drive(pin, on ? 100 : 0);
    }

    void follow(int step_pin, int dir_pin, bool invert, double units, double per_unit, long& at) {
        long delta = std::lround(units * per_unit) - at;
        if (delta == 0) return;
        if (delta > kMaxStepsPerApply) delta = kMaxStepsPerApply;
        if (delta < -kMaxStepsPerApply) delta = -kMaxStepsPerApply;
        if (stalled()) return;
        board_.pulse_steps(step_pin, dir_pin, (delta > 0) != invert, delta > 0 ? delta : -delta);
        at += delta;
        stall_watch_ = kStallWatchTurns;
    }

    /// Reads the stall warning. A stall: the positions are no longer known, so the motors are released until the node restarts.
    bool stalled() {
        if (setup_.pins.motor_diag < 0 || !board_.read_digital(setup_.pins.motor_diag)) return false;
        motor_fault_ = true;
        board_.write_digital(setup_.pins.motor_enable, setup_.pins.motor_enable_active_low);
        node_.head().motor_lost();
        return true;
    }

    /// The pins follow what the head has decided.
    void apply() {
        const MachinePins& p = setup_.pins;
        const Settings& s = setup_.head;
        const Head& head = node_.head();
        const Actuators& acts = node_.actuators();
        drive(p.pump, head.pump());
        // the drivers are enabled only once the parked nozzles are confirmed: until then a low nozzle can be lifted by hand
        if (!motors_enabled_ && !motor_fault_ && head.parked() && any_motor_live()) {
            board_.write_digital(p.motor_enable, !p.motor_enable_active_low);
            motors_enabled_ = true;
        }
        // the last steps of a move are sent after they are asked for: the warning is read for a few turns more
        if (!motor_fault_ && stall_watch_ > 0) { --stall_watch_; stalled(); }
        bool all_z = true;
        for (int n = 1; n <= s.nozzles; ++n) {
            const NozzlePins& z = p.nozzle[n - 1];
            const Nozzle& state = head.nozzle(n);
            drive(z.valve, state.valve);
            drive(z.blow, state.blow);
            all_z = all_z && z_motor_live(p, n);
            if (motor_fault_) continue;
            if (z_motor_live(p, n)) follow(z.z_step, z.z_dir, z.z_invert, state.z, p.z_steps_per_mm, z_at_[n - 1]);
            if (r_motor_live(p, n) && !motor_fault_) follow(z.r_step, z.r_dir, z.r_invert, state.a, p.rot_steps_per_deg, r_at_[n - 1]);
        }
        if (p.light_up >= 0) board_.write_pwm(p.light_up, head.light_up());
        if (p.light_down >= 0) board_.write_pwm(p.light_down, head.light_down());
        for (int i = 1; i <= kMaxActuators; ++i) {
            if (!acts.configured(i)) continue;
            const ActuatorCfg& a = s.actuator[i - 1];
            if (a.mode == ActuatorMode::Pwm) board_.write_pwm(a.pin, acts.level(i));
            else if (a.inverted) board_.write_digital(a.pin, acts.level(i) > 0);  // not through the bank: its fault level (low) would switch this one on
            else bank_.drive(a.pin, acts.level(i));
        }
        if (s.xy_clear_pin >= 0) {
            if (all_z && !motor_fault_) update_xy_clear_line(outputs_port_, s, head);
            else board_.write_digital(s.xy_clear_pin, !s.xy_clear_active_high);
        }
        const int held = !head.safe() ? 0 : (head.stop_latched() ? 2 : 1);
        if (held != held_saved_) {
            board_.save_held(held);
            held_saved_ = held;
        }
        keep_calibration();
        node_.set_output_faults(bank_.faults());
        if (box_) box_->busy = busy();
    }

    /// One line for each nozzle: its number, its zero and scale, and the zero and scale of the settings it was calibrated over. When a person changes those two settings, the
    /// kept calibration is left aside: what was written by hand wins.
    void restore_calibration() {
        const std::string text = board_.load_calibration();
        std::size_t pos = 0;
        while (pos < text.size()) {
            std::size_t end = text.find('\n', pos);
            if (end == std::string::npos) end = text.size();
            int n = 0;
            double zero = 0, scale = 0, base_zero = 0, base_scale = 0;
            if (std::sscanf(text.substr(pos, end - pos).c_str(), "%d %lf %lf %lf %lf", &n, &zero, &scale, &base_zero, &base_scale) == 5
                && base_zero == setup_.head.pressure_zero && base_scale == setup_.head.pressure_scale)
                node_.head().restore_calibration(n, zero, scale);
            pos = end + 1;
        }
        for (int i = 1; i <= setup_.head.nozzles; ++i) {
            zero_kept_[i - 1] = node_.head().nozzle(i).zero;
            scale_kept_[i - 1] = node_.head().nozzle(i).scale;
        }
    }

    void keep_calibration() {
        bool changed = false;
        for (int i = 1; i <= setup_.head.nozzles; ++i) {
            const Nozzle& z = node_.head().nozzle(i);
            if (z.zero == zero_kept_[i - 1] && z.scale == scale_kept_[i - 1]) continue;
            zero_kept_[i - 1] = z.zero;
            scale_kept_[i - 1] = z.scale;
            changed = true;
        }
        if (!changed) return;
        std::string text;
        for (int i = 1; i <= setup_.head.nozzles; ++i) {
            const Nozzle& z = node_.head().nozzle(i);
            if (z.zero == setup_.head.pressure_zero && z.scale == setup_.head.pressure_scale) continue;
            char line[128];
            std::snprintf(line, sizeof line, "%d %.17g %.17g %.17g %.17g\n", i, z.zero, z.scale, setup_.head.pressure_zero, setup_.head.pressure_scale);
            text += line;
        }
        board_.save_calibration(text);
    }

    BoardPort& board_;
    MachineSetup setup_;
    Outputs outputs_port_;
    OutputBank bank_;
    Node node_;
    long z_at_[kMaxNozzles] = {0, 0, 0, 0, 0, 0};
    long r_at_[kMaxNozzles] = {0, 0, 0, 0, 0, 0};
    bool motor_fault_ = false;
    bool motors_enabled_ = false;
    static constexpr int kStallWatchTurns = 3;
    int stall_watch_ = 0;
    int held_saved_ = 0;
    double zero_kept_[kMaxNozzles] = {0, 0, 0, 0, 0, 0};
    double scale_kept_[kMaxNozzles] = {0, 0, 0, 0, 0, 0};
    ParkedBox* box_ = nullptr;
};

}  // namespace pnp_head
