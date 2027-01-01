// =============================================================================
// EH3D-NODE-PNP-HEAD - core/head_config.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-PNP-HEAD - core/head_config.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
// Every tuned value of the node lives in one settings file (head.cfg), never in the code. A value out of range or a key nobody knows is reported and the default stays,
// so a typing mistake never turns a safety limit off. The defaults are the conservative ones: the calibration of the pressure sensors is off, and when the server is lost
// the pump stops and the valves close.
#pragma once

#include <cstdint>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "cfg_text.hpp"
#include "stop_input.hpp"

namespace pnp_head {

/// The shortest token a node takes (a token of one character is guessed at the speed of the network); a node with no token refuses every order that moves or changes something.
constexpr std::size_t kMinTokenLength = 8;

constexpr int kMaxNozzles = 6;
/// The generic actuators a head can have besides the pump, the valves and the lights (a clamp, a fan, a lamp...): each is set by the pin it sits on.
constexpr int kMaxActuators = 4;
/// The highest pin number a setting may name (the pins of the ESP32-S3 go from 0 to 48).
constexpr int kMaxPin = 48;

/// How a generic actuator is driven: on or off, or with a duty cycle from 0 to 100 percent.
enum class ActuatorMode { OnOff, Pwm };

struct ActuatorCfg {
    int pin = -1;                       // -1..48: -1 is "none", the actuator does not exist and every order to it is refused
    ActuatorMode mode = ActuatorMode::OnOff;
    bool inverted = false;              // the pin is low when the actuator is on
    int max_on_s = 60;                  // 1..86400: the longest the actuator may stay on; then it is switched off and refuses to start again until it is told to stop
};

enum class SafeVacuum { Off, Hold };

/// How the vacuum of one nozzle is sensed: a pressure sensor read as a number (filtered, calibrated) or a vacuum switch read as a level (on or off).
enum class SensorKind { Analog, Digital };

struct Settings {
    // the link
    std::string name = "pnp-head";
    std::string token;                  // write-only: never shown, never logged; empty: the node refuses every command that moves or changes something
    std::uint16_t port = 80;            // 1..65535
    // the guard on the token: the node refuses a source that has sent too many wrong tokens, for a wait that doubles with every further one
    int token_brake_tries = 5;          // 0..100: wrong tokens in a row from one source before it is refused for a while; 0 = no brake
    int token_brake_first_wait_ms = 1000;   // 100..60000
    int token_brake_max_wait_ms = 300000;   // 1000..3600000
    // a stop only makes the node safer, so it is taken with no token (at a limited rate); off: it needs the token like every other order
    bool open_stop = true;
    int open_stop_gap_ms = 250;         // 0..10000: the least time between two stops that carry no token; 0 = no limit
    // the head
    int nozzles = 2;                    // 1..6
    // the Z axis of every nozzle, in mm: 0 is the lowest point of the travel and the numbers go up
    double z_min_mm = 0.0;              // -100..100
    double z_max_mm = 40.0;             // 1..300
    double z_safe_mm = 35.0;            // the height the nozzles go to when the node is safe
    double z_speed_mm_s = 30.0;         // 1..300
    // the rotation of every nozzle, in degrees
    double rot_min_deg = -180.0;        // -3600..0
    double rot_max_deg = 180.0;         // 0..3600
    double rot_speed_deg_s = 360.0;     // 10..3600
    // the interlocks
    double rotate_min_z_mm = 10.0;      // a nozzle is not turned below this height (a part on the board or in the tape could be hit)
    double release_max_z_mm = 5.0;      // a part is released only at or below this height (it would fall from higher)
    // the vacuum, in kPa below the air pressure
    double vacuum_target_kpa = 50.0;    // 5..95: reached within vacuum_settle_ms means a part is held
    double vacuum_hold_min_kpa = 35.0;  // 3..95, below the target: a held part whose vacuum falls under this for vacuum_loss_ms is lost
    int vacuum_settle_ms = 600;         // 50..5000
    int vacuum_loss_ms = 100;           // 10..5000
    int blow_ms = 80;                   // 10..2000: the puff that lets a part go
    int release_check_ms = 500;         // 50..5000: after the puff of a place, the longest the vacuum may take to fall before the part counts as not released
    int pump_max_run_s = 600;           // 5..86400: the longest the pump may run without a stop
    // the pressure sensors (one per nozzle): kPa = (raw - pressure_zero) * pressure_scale
    double pressure_zero = 0.0;         // -4095..4095 (the whole range of the converter)
    double pressure_scale = 0.1;        // 0.0001..100, or the same below zero for a sensor whose signal falls as the vacuum grows
    double pressure_max_kpa = 101.0;    // 20..200: a reading above this cannot be real
    int pressure_stuck_ms = 3000;       // 500..60000: a reading that does not change at all for this long while a valve is open is a dead sensor
    int pressure_samples = 4;           // 1..32: readings averaged
    SensorKind sensor[kMaxNozzles] = {SensorKind::Analog, SensorKind::Analog, SensorKind::Analog, SensorKind::Analog, SensorKind::Analog, SensorKind::Analog};  // nozzle_N_sensor = analog|digital
    bool digital_active_high = true;    // a digital sensor: a high level means that the vacuum is there (off: a low level does)
    int digital_debounce_ms = 20;       // 1..500: a digital level counts only after it has stayed the same this long; a level between the two (neither high nor low) for this long is a sensor out of range
    ActuatorCfg actuator[kMaxActuators];  // actuator_N_pin, _mode (onoff|pwm), _inverted, _max_on_s; none exists until a pin is named
    // a profile for a paste dispenser (simulated only: nothing is driven until a person names its actuator): the generic actuator that is its pump, the pressure and the width of a pulse, the pull back after it and a priming
    int dispenser_actuator = 0;         // 0..4: the number of the generic actuator that is the pump of the dispenser; 0 (the default) is no dispenser and every order to it is refused
    int dispenser_pressure_pct = 30;    // 1..100: the duty of the pump during a pulse (an on-off actuator is on at 100)
    int dispenser_pulse_ms = 40;        // 5..5000: the width of one pulse
    int dispenser_retract_ms = 30;      // 0..2000: the pump stays off this long after a pulse (the pull back of the paste) and no new pulse starts
    int dispenser_prime_ms = 0;         // 0..10000: how long a priming runs the pump; 0 means that no priming is allowed
    // the line that tells the controller of the machine that the nozzles are lifted (for a controller that does not speak HTTP); none until a pin is named
    int xy_clear_pin = -1;              // -1..48: -1 is "none", no line is driven; a pin of an actuator cannot be used (the line goes back to none)
    bool xy_clear_active_high = true;   // the line is high when the nozzles are lifted (off: it is low then); the other level is the one of a head that cannot say it
    double selftest_min_kpa = 5.0;     // 1..40: the vacuum a valve must make with nothing under the nozzle for the self-check to call it open
    int selftest_release_ms = 500;      // 100..5000: how long the self-check waits for the vacuum to fall again after the valve closes
    bool calibration_enabled = false;   // the calibration of the sensors changes what the limits mean: off until a person switches it on
    // the lights, in percent, at the start
    int light_up_pct = 0;               // 0..100
    int light_down_pct = 0;             // 0..100
    // the interlock of the X and Y axes of the machine: the nozzles are "raised" when they are at or above z_safe_mm (rotate_min_z_mm is for turning only and is not used here)
    double interlock_z_tolerance_mm = 0.5;  // 0..5: how far under z_safe_mm a nozzle may be and still count as raised
    // the watch over the server and what the node does when it is lost
    int link_lost_ms = 2000;            // 500..600000
    // what has to be heard before a person's acknowledgement clears the safe state: a run of reads of the status with the token, none further apart than link_lost_ms (0 and 0: nothing)
    int ack_min_heartbeats = 3;         // 0..100: the least reads in the run
    int ack_min_window_ms = 3000;       // 0..600000: the least time since the first read of the run
    bool safe_z_retract = true;         // go up to z_safe_mm in the safe state
    SafeVacuum safe_vacuum = SafeVacuum::Off;  // off: the pump stops and the valves close (a part may fall); hold: they stay as they were
    // the physical stop button (core/stop_input.hpp): off until a person says that it is wired and on which pin
    StopMode stop_input = StopMode::Off;     // off or nc (a normally closed contact to ground: pressed or a broken wire stops). A value that cannot be read counts as nc, the safe side
    int stop_pin = -1;                       // -1..48: -1 is "none"; nc with no pin holds the node stopped
    int stop_release_ms = 50;                // 0..5000: how long the loop must stay closed before it counts as closed again
};

struct Problem {
    std::string key;
    std::string code;  // unknown_key, bad_value, out_of_range
};

inline const char* safe_vacuum_text(SafeVacuum v) { return v == SafeVacuum::Hold ? "hold" : "off"; }
inline const char* sensor_text(SensorKind k) { return k == SensorKind::Digital ? "digital" : "analog"; }

namespace detail {

inline void set_int(const std::string& key, const std::string& v, long long lo, long long hi, int& target, std::vector<Problem>& out) {
    long long n = 0;
    if (!cfg::parse_int(v, lo, hi, n)) { out.push_back({key, "out_of_range"}); return; }
    target = static_cast<int>(n);
}

inline void set_double(const std::string& key, const std::string& v, double lo, double hi, double& target, std::vector<Problem>& out) {
    double d = 0;
    if (!cfg::parse_double(v, lo, hi, d)) { out.push_back({key, "out_of_range"}); return; }
    target = d;
}

inline void set_bool(const std::string& key, const std::string& v, bool& target, std::vector<Problem>& out) {
    bool b = false;
    if (!cfg::parse_bool(v, b)) { out.push_back({key, "bad_value"}); return; }
    target = b;
}

/// `nozzle_N_sensor` with N from 1 to 6: gives N.
inline bool sensor_key(const std::string& key, long long& n) {
    const std::string head = "nozzle_", tail = "_sensor";
    if (key.size() != head.size() + 1 + tail.size() || key.compare(0, head.size(), head) != 0 || key.compare(key.size() - tail.size(), tail.size(), tail) != 0) return false;
    const char c = key[head.size()];
    if (c < '1' || c > '0' + kMaxNozzles) return false;
    n = c - '0';
    return true;
}

/// `actuator_N_<what>` with N from 1 to 4: gives N and the rest of the key.
inline bool actuator_key(const std::string& key, long long& n, std::string& what) {
    const std::string head = "actuator_";
    if (key.size() < head.size() + 3 || key.compare(0, head.size(), head) != 0) return false;
    const char c = key[head.size()];
    if (c < '1' || c > '0' + kMaxActuators || key[head.size() + 1] != '_') return false;
    n = c - '0';
    what = key.substr(head.size() + 2);
    return true;
}

inline bool name_ok(const std::string& n) {
    if (n.empty() || n.size() > 32) return false;
    for (char c : n)
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')) return false;
    return true;
}

}  // namespace detail

/// Reads the text of a settings file into `s` (which holds the defaults or the values read before). Returns what was refused.
inline std::vector<Problem> parse_settings(const std::string& text, Settings& s) {
    std::vector<Problem> out;
    std::size_t pos = 0;
    while (pos <= text.size()) {
        std::size_t end = text.find('\n', pos);
        if (end == std::string::npos) end = text.size();
        std::string key, v;
        if (cfg::split_line(text.substr(pos, end - pos), key, v)) {
            long long n = 0;
            std::string what;
            if (key == "name") { if (detail::name_ok(v)) s.name = v; else out.push_back({key, "bad_value"}); }
            else if (key == "token") { if (v.empty() || (v.size() >= kMinTokenLength && v.size() <= 64)) s.token = v; else out.push_back({key, "out_of_range"}); }   // 8 to 64 characters, or none
            else if (key == "token_brake_tries") detail::set_int(key, v, 0, 100, s.token_brake_tries, out);
            else if (key == "token_brake_first_wait_ms") detail::set_int(key, v, 100, 60000, s.token_brake_first_wait_ms, out);
            else if (key == "token_brake_max_wait_ms") detail::set_int(key, v, 1000, 3600000, s.token_brake_max_wait_ms, out);
            else if (key == "open_stop") detail::set_bool(key, v, s.open_stop, out);
            else if (key == "open_stop_gap_ms") detail::set_int(key, v, 0, 10000, s.open_stop_gap_ms, out);
            else if (key == "port") { if (cfg::parse_int(v, 1, 65535, n)) s.port = static_cast<std::uint16_t>(n); else out.push_back({key, "out_of_range"}); }
            else if (key == "nozzles") detail::set_int(key, v, 1, kMaxNozzles, s.nozzles, out);
            else if (key == "z_min_mm") detail::set_double(key, v, -100, 100, s.z_min_mm, out);
            else if (key == "z_max_mm") detail::set_double(key, v, 1, 300, s.z_max_mm, out);
            else if (key == "z_safe_mm") detail::set_double(key, v, -100, 300, s.z_safe_mm, out);
            else if (key == "z_speed_mm_s") detail::set_double(key, v, 1, 300, s.z_speed_mm_s, out);
            else if (key == "rot_min_deg") detail::set_double(key, v, -3600, 0, s.rot_min_deg, out);
            else if (key == "rot_max_deg") detail::set_double(key, v, 0, 3600, s.rot_max_deg, out);
            else if (key == "rot_speed_deg_s") detail::set_double(key, v, 10, 3600, s.rot_speed_deg_s, out);
            else if (key == "rotate_min_z_mm") detail::set_double(key, v, -100, 300, s.rotate_min_z_mm, out);
            else if (key == "release_max_z_mm") detail::set_double(key, v, -100, 300, s.release_max_z_mm, out);
            else if (key == "vacuum_target_kpa") detail::set_double(key, v, 5, 95, s.vacuum_target_kpa, out);
            else if (key == "vacuum_hold_min_kpa") detail::set_double(key, v, 3, 95, s.vacuum_hold_min_kpa, out);
            else if (key == "vacuum_settle_ms") detail::set_int(key, v, 50, 5000, s.vacuum_settle_ms, out);
            else if (key == "vacuum_loss_ms") detail::set_int(key, v, 10, 5000, s.vacuum_loss_ms, out);
            else if (key == "blow_ms") detail::set_int(key, v, 10, 2000, s.blow_ms, out);
            else if (key == "release_check_ms") detail::set_int(key, v, 50, 5000, s.release_check_ms, out);
            else if (key == "pump_max_run_s") detail::set_int(key, v, 5, 86400, s.pump_max_run_s, out);
            else if (key == "pressure_zero") detail::set_double(key, v, -4095, 4095, s.pressure_zero, out);
            else if (key == "pressure_scale") {
                double scale = s.pressure_scale;
                const std::size_t before = out.size();
                detail::set_double(key, v, -100, 100, scale, out);
                if (out.size() == before) {
                    if (std::fabs(scale) >= 0.0001) s.pressure_scale = scale;
                    else out.push_back({key, "out_of_range"});  // a scale of zero reads no vacuum at all
                }
            }
            else if (key == "pressure_max_kpa") detail::set_double(key, v, 20, 200, s.pressure_max_kpa, out);
            else if (key == "pressure_stuck_ms") detail::set_int(key, v, 500, 60000, s.pressure_stuck_ms, out);
            else if (key == "pressure_samples") detail::set_int(key, v, 1, 32, s.pressure_samples, out);
            else if (key == "digital_active_high") detail::set_bool(key, v, s.digital_active_high, out);
            else if (key == "digital_debounce_ms") detail::set_int(key, v, 1, 500, s.digital_debounce_ms, out);
            else if (key == "interlock_z_tolerance_mm") detail::set_double(key, v, 0, 5, s.interlock_z_tolerance_mm, out);
            else if (detail::sensor_key(key, n)) { if (v == "analog") s.sensor[n - 1] = SensorKind::Analog; else if (v == "digital") s.sensor[n - 1] = SensorKind::Digital; else out.push_back({key, "bad_value"}); }
            else if (detail::actuator_key(key, n, what)) {
                ActuatorCfg& a = s.actuator[n - 1];
                long long v2 = 0;
                if (what == "pin") { if (cfg::parse_int(v, -1, kMaxPin, v2)) a.pin = static_cast<int>(v2); else out.push_back({key, "out_of_range"}); }
                else if (what == "mode") { if (v == "onoff") a.mode = ActuatorMode::OnOff; else if (v == "pwm") a.mode = ActuatorMode::Pwm; else out.push_back({key, "bad_value"}); }
                else if (what == "inverted") detail::set_bool(key, v, a.inverted, out);
                else if (what == "max_on_s") detail::set_int(key, v, 1, 86400, a.max_on_s, out);
                else out.push_back({key, "unknown_key"});
            }
            else if (key == "dispenser_actuator") detail::set_int(key, v, 0, kMaxActuators, s.dispenser_actuator, out);
            else if (key == "dispenser_pressure_pct") detail::set_int(key, v, 1, 100, s.dispenser_pressure_pct, out);
            else if (key == "dispenser_pulse_ms") detail::set_int(key, v, 5, 5000, s.dispenser_pulse_ms, out);
            else if (key == "dispenser_retract_ms") detail::set_int(key, v, 0, 2000, s.dispenser_retract_ms, out);
            else if (key == "dispenser_prime_ms") detail::set_int(key, v, 0, 10000, s.dispenser_prime_ms, out);
            else if (key == "xy_clear_pin") { if (cfg::parse_int(v, -1, kMaxPin, n)) s.xy_clear_pin = static_cast<int>(n); else out.push_back({key, "out_of_range"}); }
            else if (key == "xy_clear_active_high") detail::set_bool(key, v, s.xy_clear_active_high, out);
            else if (key == "selftest_min_kpa") detail::set_double(key, v, 1, 40, s.selftest_min_kpa, out);
            else if (key == "selftest_release_ms") detail::set_int(key, v, 100, 5000, s.selftest_release_ms, out);
            else if (key == "calibration_enabled") detail::set_bool(key, v, s.calibration_enabled, out);
            else if (key == "light_up_pct") detail::set_int(key, v, 0, 100, s.light_up_pct, out);
            else if (key == "light_down_pct") detail::set_int(key, v, 0, 100, s.light_down_pct, out);
            else if (key == "link_lost_ms") detail::set_int(key, v, 500, 600000, s.link_lost_ms, out);
            else if (key == "ack_min_heartbeats") detail::set_int(key, v, 0, 100, s.ack_min_heartbeats, out);
            else if (key == "ack_min_window_ms") detail::set_int(key, v, 0, 600000, s.ack_min_window_ms, out);
            else if (key == "stop_input") {
                if (v == "off") s.stop_input = StopMode::Off;
                else { if (v != "nc") out.push_back({key, "bad_value"}); s.stop_input = StopMode::Nc; }   // a typing mistake must not switch a stop button off
            }
            else if (key == "stop_pin") { long long pin = 0; if (cfg::parse_int(v, -1, kMaxPin, pin)) s.stop_pin = static_cast<int>(pin); else out.push_back({key, "out_of_range"}); }
            else if (key == "stop_release_ms") detail::set_int(key, v, 0, 5000, s.stop_release_ms, out);
            else if (key == "safe_z_retract") detail::set_bool(key, v, s.safe_z_retract, out);
            else if (key == "safe_vacuum") { if (v == "off") s.safe_vacuum = SafeVacuum::Off; else if (v == "hold") s.safe_vacuum = SafeVacuum::Hold; else out.push_back({key, "bad_value"}); }
            else out.push_back({key, "unknown_key"});
        }
        pos = end + 1;
    }
    // the settings must also agree with each other; a group that does not goes back to the defaults, the safe way
    Settings d;
    if (s.stop_input == StopMode::Nc) {
        if (s.stop_pin < 0) out.push_back({"stop_pin", "out_of_range"});   // asked for with no pin to read: the node stays stopped
        else {
            // nothing may drive the pin of the stop button: whatever else named it goes back to "none"
            for (int i = 0; i < kMaxActuators; ++i)
                if (s.actuator[i].pin == s.stop_pin) { out.push_back({"actuator_" + std::to_string(i + 1) + "_pin", "out_of_range"}); s.actuator[i].pin = -1; }
            if (s.xy_clear_pin == s.stop_pin) { out.push_back({"xy_clear_pin", "out_of_range"}); s.xy_clear_pin = -1; }
        }
    }
    // two actuators on one pin would fight: the later one goes back to "none"
    for (int i = 0; i < kMaxActuators; ++i)
        for (int j = 0; j < i; ++j)
            if (s.actuator[i].pin >= 0 && s.actuator[i].pin == s.actuator[j].pin) { out.push_back({"actuator_" + std::to_string(i + 1) + "_pin", "out_of_range"}); s.actuator[i].pin = -1; break; }
    // the line of the lifted nozzles on the pin of an actuator would fight it: the line goes back to "none"
    if (s.xy_clear_pin >= 0)
        for (int i = 0; i < kMaxActuators; ++i)
            if (s.actuator[i].pin == s.xy_clear_pin) { out.push_back({"xy_clear_pin", "out_of_range"}); s.xy_clear_pin = -1; break; }
    // a dispenser needs a pump that exists, and a pulse or a priming longer than the longest time of its actuator would be cut off by it: there is no dispenser then (the safe way)
    if (s.dispenser_actuator > 0) {
        const ActuatorCfg& pump = s.actuator[s.dispenser_actuator - 1];
        const long long limit_ms = static_cast<long long>(pump.max_on_s) * 1000;
        if (pump.pin < 0) { out.push_back({"dispenser_actuator", "out_of_range"}); s.dispenser_actuator = 0; }
        else if (s.dispenser_pulse_ms > limit_ms) { out.push_back({"dispenser_pulse_ms", "out_of_range"}); s.dispenser_actuator = 0; s.dispenser_pulse_ms = d.dispenser_pulse_ms; }
        else if (s.dispenser_prime_ms > limit_ms) { out.push_back({"dispenser_prime_ms", "out_of_range"}); s.dispenser_actuator = 0; s.dispenser_prime_ms = d.dispenser_prime_ms; }
    }
    if (s.vacuum_hold_min_kpa >= s.vacuum_target_kpa) { out.push_back({"vacuum_hold_min_kpa", "out_of_range"}); s.vacuum_hold_min_kpa = d.vacuum_hold_min_kpa; s.vacuum_target_kpa = d.vacuum_target_kpa; }
    if (!(s.z_min_mm < s.z_max_mm) || s.z_safe_mm < s.z_min_mm || s.z_safe_mm > s.z_max_mm) { out.push_back({"z_safe_mm", "out_of_range"}); s.z_min_mm = d.z_min_mm; s.z_max_mm = d.z_max_mm; s.z_safe_mm = d.z_safe_mm; }
    if (s.rotate_min_z_mm > s.z_max_mm) { out.push_back({"rotate_min_z_mm", "out_of_range"}); s.rotate_min_z_mm = s.z_max_mm; }  // turn only when fully up: the safest
    if (s.release_max_z_mm < s.z_min_mm) { out.push_back({"release_max_z_mm", "out_of_range"}); s.release_max_z_mm = d.release_max_z_mm; }
    if (s.digital_debounce_ms >= s.vacuum_settle_ms) { out.push_back({"digital_debounce_ms", "out_of_range"}); s.digital_debounce_ms = d.digital_debounce_ms; s.vacuum_settle_ms = d.vacuum_settle_ms; }  // a level that needs longer than the pick is allowed can never be seen
    return out;
}

/// The text of the settings as a file (the token is never written).
inline std::string settings_text(const Settings& s) {
    char b[3200];
    std::snprintf(b, sizeof b,
                  "name = %s\nport = %u\nnozzles = %d\nz_min_mm = %g\nz_max_mm = %g\nz_safe_mm = %g\nz_speed_mm_s = %g\nrot_min_deg = %g\nrot_max_deg = %g\nrot_speed_deg_s = %g\n"
                  "rotate_min_z_mm = %g\nrelease_max_z_mm = %g\nvacuum_target_kpa = %g\nvacuum_hold_min_kpa = %g\nvacuum_settle_ms = %d\nvacuum_loss_ms = %d\nblow_ms = %d\n"
                  "pump_max_run_s = %d\npressure_zero = %g\npressure_scale = %g\npressure_max_kpa = %g\npressure_stuck_ms = %d\npressure_samples = %d\ncalibration_enabled = %d\n"
                  "light_up_pct = %d\nlight_down_pct = %d\nlink_lost_ms = %d\nsafe_z_retract = %d\nsafe_vacuum = %s\n"
                  "nozzle_1_sensor = %s\nnozzle_2_sensor = %s\nnozzle_3_sensor = %s\nnozzle_4_sensor = %s\nnozzle_5_sensor = %s\nnozzle_6_sensor = %s\ndigital_active_high = %d\n"
                  "digital_debounce_ms = %d\ninterlock_z_tolerance_mm = %g\n",
                  s.name.c_str(), static_cast<unsigned>(s.port), s.nozzles, s.z_min_mm, s.z_max_mm, s.z_safe_mm, s.z_speed_mm_s, s.rot_min_deg, s.rot_max_deg, s.rot_speed_deg_s,
                  s.rotate_min_z_mm, s.release_max_z_mm, s.vacuum_target_kpa, s.vacuum_hold_min_kpa, s.vacuum_settle_ms, s.vacuum_loss_ms, s.blow_ms, s.pump_max_run_s,
                  s.pressure_zero, s.pressure_scale, s.pressure_max_kpa, s.pressure_stuck_ms, s.pressure_samples, s.calibration_enabled ? 1 : 0, s.light_up_pct, s.light_down_pct,
                  s.link_lost_ms, s.safe_z_retract ? 1 : 0, safe_vacuum_text(s.safe_vacuum), sensor_text(s.sensor[0]), sensor_text(s.sensor[1]), sensor_text(s.sensor[2]),
                  sensor_text(s.sensor[3]), sensor_text(s.sensor[4]), sensor_text(s.sensor[5]), s.digital_active_high ? 1 : 0, s.digital_debounce_ms, s.interlock_z_tolerance_mm);
    std::string text = b;
    for (int i = 0; i < kMaxActuators; ++i) {
        char a[200];
        const ActuatorCfg& c = s.actuator[i];
        std::snprintf(a, sizeof a, "actuator_%d_pin = %d\nactuator_%d_mode = %s\nactuator_%d_inverted = %d\nactuator_%d_max_on_s = %d\n", i + 1, c.pin, i + 1,
                      c.mode == ActuatorMode::Pwm ? "pwm" : "onoff", i + 1, c.inverted ? 1 : 0, i + 1, c.max_on_s);
        text += a;
    }
    char t[400];
    std::snprintf(t, sizeof t, "selftest_min_kpa = %g\nselftest_release_ms = %d\ndispenser_actuator = %d\ndispenser_pressure_pct = %d\ndispenser_pulse_ms = %d\ndispenser_retract_ms = %d\ndispenser_prime_ms = %d\n"
                  "xy_clear_pin = %d\nxy_clear_active_high = %d\n",
                  s.selftest_min_kpa, s.selftest_release_ms, s.dispenser_actuator, s.dispenser_pressure_pct, s.dispenser_pulse_ms, s.dispenser_retract_ms, s.dispenser_prime_ms,
                  s.xy_clear_pin, s.xy_clear_active_high ? 1 : 0);
    text += t;
    char g[240];
    std::snprintf(g, sizeof g, "token_brake_tries = %d\ntoken_brake_first_wait_ms = %d\ntoken_brake_max_wait_ms = %d\nopen_stop = %d\nopen_stop_gap_ms = %d\n", s.token_brake_tries,
                  s.token_brake_first_wait_ms, s.token_brake_max_wait_ms, s.open_stop ? 1 : 0, s.open_stop_gap_ms);
    text += g;
    std::snprintf(g, sizeof g, "ack_min_heartbeats = %d\nack_min_window_ms = %d\n", s.ack_min_heartbeats, s.ack_min_window_ms);
    text += g;
    std::snprintf(g, sizeof g, "release_check_ms = %d\n", s.release_check_ms);
    text += g;
    char p[120];
    std::snprintf(p, sizeof p, "stop_input = %s\nstop_pin = %d\nstop_release_ms = %d\n", stop_mode_text(s.stop_input), s.stop_pin, s.stop_release_ms);
    text += p;
    return text;
}

}  // namespace pnp_head
