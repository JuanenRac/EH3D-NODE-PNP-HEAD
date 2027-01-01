// =============================================================================
// EH3D-NODE-PNP-HEAD - core/head_twin.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The board of the machine on a computer (evidence = simulator): pins that keep what was written to them, a vacuum that appears when the pump and the valve of a nozzle are on,
// motors that count their steps, the bytes sent to the drivers and a queue of requests in the place of the network. The numbers are made up for the tests.
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "head_machine.hpp"

namespace pnp_head {

class TwinBoard : public BoardPort {
public:
    explicit TwinBoard(const MachineSetup& setup) : setup_(setup) {}

    std::map<int, bool> outputs;       // the digital outputs that were set up, and their level
    std::map<int, int> pwm;            // the PWM outputs and their duty
    std::map<int, bool> inputs;        // the level an input reads (a test sets it)
    std::map<int, long> position;      // step pin -> signed steps
    std::map<int, int> stuck;          // an output that reads this level whatever is written (a broken line)
    std::vector<std::uint8_t> uart;    // every byte sent to the drivers
    bool part[kMaxNozzles] = {false, false, false, false, false, false};  // a part under the nozzle seals it
    std::vector<std::string> requests;  // what arrives next on the machine port
    std::vector<std::string> answers;   // what went back
    std::uint32_t source = 0xC0A80001u;
    double forced_kpa[kMaxNozzles] = {-1, -1, -1, -1, -1, -1};  // a sensor that reads this whatever the pump and the valve do (below 0: it follows them)
    int diag_pin = -1;                  // the pin of the stall warning that rises once a motor has taken diag_after steps
    long diag_after = 0;
    int held = 0;                       // what the node keeps through a restart: 0 nothing, 1 the safe state, 2 the physical stop

    int alive_calls = 0;                // how often a waiting order told the watchdog that the task is there
    void alive() override { ++alive_calls; }

    int load_held() override { return held; }
    void save_held(int code) override { held = code; }
    std::string calibration;            // the calibrations of the sensors that the node keeps through a restart
    std::string load_calibration() override { return calibration; }
    void save_calibration(const std::string& text) override { calibration = text; }

    std::uint32_t now_ms() const override { return now_; }
    void sleep_ms(std::uint32_t ms) override { now_ += ms; }
    void setup_output(int pin, bool level_high) override { outputs[pin] = level_high; }
    void setup_pwm(int pin, int pct) override { pwm[pin] = pct; }
    void setup_input(int pin, bool pull_up) override {
        if (inputs.count(pin) == 0) inputs[pin] = pull_up;
    }
    void write_digital(int pin, bool level_high) override { outputs[pin] = level_high; }
    bool read_digital(int pin) override {
        if (stuck.count(pin) != 0) return stuck[pin] != 0;
        if (outputs.count(pin) != 0) return outputs[pin];
        return inputs.count(pin) != 0 && inputs[pin];
    }
    void write_pwm(int pin, int pct) override { pwm[pin] = pct; }
    double read_analog(int pin) override {
        for (int i = 0; i < setup_.head.nozzles; ++i) {
            const MachinePins& p = setup_.pins;
            if (p.nozzle[i].sensor != pin) continue;
            const bool pulling = p.pump >= 0 && outputs[p.pump] && p.nozzle[i].valve >= 0 && outputs[p.nozzle[i].valve];
            const double kpa = forced_kpa[i] >= 0 ? forced_kpa[i] : (pulling ? (part[i] ? 70.0 : 12.0) : 0.0);
            // a real line is never still (a reading that never changes would be judged a dead sensor): a little noise that changes with the time
            return kpa / setup_.head.pressure_scale + setup_.head.pressure_zero + static_cast<double>((now_ / 10u) % 3u);
        }
        return 0.0;
    }
    void pulse_steps(int step_pin, int, bool forward, long count) override {
        position[step_pin] += forward ? count : -count;
        if (diag_pin >= 0 && (position[step_pin] >= diag_after || position[step_pin] <= -diag_after)) inputs[diag_pin] = true;
    }
    void uart_begin(int, int) override {}
    void uart_write(const std::uint8_t* data, std::size_t length) override { uart.insert(uart.end(), data, data + length); }
    void serve(const std::function<std::string(const std::string&, std::uint32_t)>& answer) override {
        while (!requests.empty()) {
            const std::string raw = requests.front();
            requests.erase(requests.begin());
            answers.push_back(answer(raw, source));
        }
    }

private:
    MachineSetup setup_;
    std::uint32_t now_ = 1000;
};

}  // namespace pnp_head
