// =============================================================================
// EH3D-NODE-PNP-HEAD - tests/test_machine.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The machine part of the firmware on the twin of the board (evidence = simulator): the pins of the settings, what is refused, what reaches the pins, the steps of the motors and the
// bytes for their drivers.
#include <cmath>
#include <functional>
#include <string>
#include <vector>

#include "../core/head_twin.hpp"
#include "../core/node_config.hpp"
#include "check.hpp"

using namespace pnp_head;

namespace {
const char* const kToken = "a-test-token";

const char* const kWired =
    "nozzles = 2\n"
    "pin_pump = 4\npin_valve_1 = 5\npin_valve_2 = 6\npin_blow_1 = 7\npin_blow_2 = 15\npin_sensor_1 = 1\npin_sensor_2 = 2\n"
    "pin_light_up = 16\npin_light_down = 17\n"
    "pin_motor_enable = 18\npin_uart_tx = 21\n"
    "pin_z_step_1 = 38\npin_z_dir_1 = 39\npin_z_step_2 = 40\npin_z_dir_2 = 41\n"
    "pin_r_step_1 = 42\npin_r_dir_1 = 47\npin_r_step_2 = 48\npin_r_dir_2 = 8\n"
    "z_uart_addr_1 = 0\nz_uart_addr_2 = 1\nr_uart_addr_1 = 2\nr_uart_addr_2 = 3\n"
    "motors_start_parked = 1\nxy_clear_pin = 43\n";

std::string request(const std::string& line, const std::string& token = kToken) {
    return line + " HTTP/1.1\r\nAuthorization: Bearer " + token + "\r\n\r\n";
}

struct Rig {
    MachineSetup setup;
    TwinBoard board;
    Machine machine;
    explicit Rig(const std::string& text) : setup(load_machine(text, kToken)), board(setup), machine(board, setup) { machine.begin(); }
    Rig(const std::string& text, const std::function<void(TwinBoard&)>& before) : setup(load_machine(text, kToken)), board(setup), machine(board, setup) {
        before(board);
        machine.begin();
    }
    std::string ask(const std::string& line, const std::string& token = kToken) {
        board.requests.push_back(request(line, token));
        const std::size_t before = board.answers.size();
        machine.run_once();
        return board.answers.size() > before ? board.answers[before] : std::string();
    }
    void run(int turns) { for (int i = 0; i < turns; ++i) machine.run_once(); }
    void confirm() { CHECK(ask("POST /api/parked").find("200 OK") != std::string::npos); }   // a person says that the nozzles are at the top
};

bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
bool refused(const std::string& text, const std::string& key) {
    for (const Problem& p : load_machine(text, kToken).problems)
        if (p.key == key) return true;
    return false;
}
}  // namespace

TEST(with_no_pin_named_nothing_is_set_up_and_every_order_that_needs_hardware_is_refused) {
    Rig rig("");
    CHECK(rig.setup.ok());
    CHECK(rig.setup.head.port == kDefaultMachinePort);
    CHECK(rig.board.outputs.empty());
    CHECK(rig.board.pwm.empty());
    CHECK(has(rig.ask("POST /api/nozzle/pick?n=1"), "not_wired"));
    CHECK(has(rig.ask("POST /api/z?n=1&mm=10"), "no_motor"));
    CHECK(has(rig.ask("POST /api/rotate?n=1&deg=10"), "no_motor"));
    CHECK(has(rig.ask("POST /api/xy?moving=1"), "no_motor"));
    CHECK(has(rig.ask("POST /api/light?up=50"), "not_wired"));
    CHECK(has(rig.ask("POST /api/stop"), "200 OK"));
    CHECK(rig.board.outputs.empty());
}

TEST(the_check_of_the_head_is_refused_while_the_vacuum_of_a_nozzle_is_not_wired) {
    std::string text = kWired;
    text.erase(text.find("pin_valve_2 = 6\n"), 16);
    Rig rig(text);
    CHECK(rig.setup.ok());
    CHECK(has(rig.ask("POST /api/selftest"), "not_wired"));
    CHECK(!rig.board.outputs[4]);
    CHECK(!rig.board.outputs[5]);
}

TEST(a_pin_of_the_board_a_strapping_pin_a_pin_named_twice_and_a_wrong_line_are_refused) {
    CHECK(refused("pin_pump = 19\n", "pin_pump"));
    CHECK(refused("pin_pump = 33\n", "pin_pump"));
    CHECK(refused("pin_pump = 0\n", "pin_pump"));
    CHECK(refused("pin_pump = 45\n", "pin_pump"));
    CHECK(refused("pin_pump = 4\npin_valve_1 = 4\n", "pin_valve_1"));
    CHECK(refused("pin_pump = 4\nactuator_1_pin = 4\n", "actuator_1_pin"));
    CHECK(refused("pin_sensor_1 = 12\n", "pin_sensor_1"));
    CHECK(!refused("nozzle_1_sensor = digital\npin_sensor_1 = 12\n", "pin_sensor_1"));
    CHECK(refused("z_uart_addr_1 = 0\n", "z_uart_addr_1"));
    CHECK(refused("pin_uart_tx = 21\nz_uart_addr_1 = 1\nr_uart_addr_1 = 1\n", "r_uart_addr_1"));
    CHECK(refused("token = something-long\n", "token"));
    CHECK(refused("port = 80\n", "port"));
    CHECK(refused("pin_pumps = 4\n", "pin_pumps"));
    CHECK(refused("just words\n", "config"));
    CHECK(refused("motor_microsteps = 3\n", "motor_microsteps"));
    CHECK(refused("pin_motor_enable = 18\npin_z_step_1 = 38\npin_z_dir_1 = 39\nz_steps_per_mm = 2000\n", "z_speed_mm_s"));
    CHECK(refused(std::string(kMaxMachineText + 1, '#'), "config"));
    CHECK(!load_machine("", "short").ok());
    CHECK(load_machine(kWired, kToken).ok());
}

TEST(at_the_start_every_output_is_off_and_the_motors_get_their_settings) {
    Rig rig(kWired);
    CHECK(rig.setup.ok());
    for (int pin : {4, 5, 6, 7, 15}) CHECK(!rig.board.outputs[pin]);
    CHECK(rig.board.pwm[16] == 0);
    CHECK(rig.board.pwm[17] == 0);
    CHECK(rig.board.outputs[18]);                         // enable is active low: high is released, until a person confirms the parked nozzles
    CHECK(rig.board.uart.size() == 4u * 4u * 8u);          // four drivers, four registers, eight bytes
    CHECK(rig.board.uart[0] == motor_uart::kSync);
    CHECK(rig.board.position[38] == 0);                    // nothing moved by itself
    CHECK(rig.board.position[42] == 0);
}

TEST(without_the_declaration_of_the_parked_nozzles_no_motor_is_driven) {
    std::string text = kWired;
    text.replace(text.find("motors_start_parked = 1"), 23, "motors_start_parked = 0");
    Rig rig(text);
    CHECK(rig.setup.ok());
    CHECK(rig.board.outputs[18]);  // left disabled
    CHECK(rig.board.uart.empty());
    CHECK(has(rig.ask("POST /api/z?n=1&mm=10"), "no_motor"));
    CHECK(rig.board.position.empty());
}

TEST(a_pick_drives_the_pump_and_the_valve_of_its_nozzle_and_a_stop_switches_nothing_on) {
    Rig rig(kWired);
    rig.board.part[0] = true;
    const std::string answer = rig.ask("POST /api/nozzle/pick?n=1");
    CHECK(has(answer, "\"why\":\"held\""));
    CHECK(rig.board.outputs[4]);
    CHECK(rig.board.outputs[5]);
    CHECK(!rig.board.outputs[6]);
    const auto before = rig.board.outputs;
    CHECK(has(rig.ask("POST /api/stop"), "200 OK"));
    rig.run(5);
    for (const auto& output : rig.board.outputs) CHECK(!output.second || (before.count(output.first) != 0 && before.at(output.first)));
}

TEST(a_move_of_the_height_and_of_the_turn_sends_the_steps_that_it_takes) {
    Rig rig(kWired);
    rig.confirm();
    CHECK(has(rig.ask("POST /api/z?n=1&mm=30"), "200 OK"));
    rig.run(5);
    CHECK(rig.board.position[38] == -800);  // 10 mm at 80 steps/mm, down
    CHECK(rig.board.position[40] == 0);
    CHECK(has(rig.ask("POST /api/rotate?n=1&deg=90"), "200 OK"));
    rig.run(5);
    CHECK(rig.board.position[42] == std::lround(90 * rig.setup.pins.rot_steps_per_deg));
}

TEST(the_line_of_the_lifted_nozzles_follows_the_head_only_when_every_z_motor_is_driven) {
    Rig rig(kWired);
    rig.confirm();
    CHECK(rig.board.outputs[43]);  // parked at the top
    rig.ask("POST /api/z?n=2&mm=10");
    rig.run(2);
    CHECK(!rig.board.outputs[43]);
    Rig bare("xy_clear_pin = 43\n");
    bare.run(2);
    CHECK(!bare.board.outputs[43]);
}

TEST(the_status_does_not_say_clear_when_the_machine_port_refuses_to_move) {
    Rig bare("xy_clear_pin = 43\n");  // no height motor: X and Y are refused, so the status must not say they are clear
    bare.run(2);
    CHECK(has(bare.ask("POST /api/xy?moving=1"), "no_motor"));
    const std::string status = bare.ask("GET /api/status");
    CHECK(has(status, "\"xy_clear\":false"));
    CHECK(!has(status, "\"xy_blocking\":\"\""));
    Rig rig(kWired);
    rig.confirm();
    rig.run(2);
    CHECK(has(rig.ask("GET /api/status"), "\"xy_clear\":true"));
}

TEST(the_calibration_of_a_sensor_is_kept_through_a_restart) {
    const std::string cfg = std::string(kWired) + "calibration_enabled = 1\n";
    std::string kept;
    double scale = 0;
    {
        Rig rig(cfg);
        rig.confirm();
        rig.run(20);
        CHECK(has(rig.ask("POST /api/vacuum/calibrate?n=2&kind=zero"), "200 OK"));
        rig.run(20);
        kept = rig.board.calibration;
        scale = rig.machine.node().head().nozzle(2).zero;
        CHECK(!kept.empty());
    }
    Rig again(cfg, [&](TwinBoard& b) { b.calibration = kept; });
    CHECK(again.machine.node().head().nozzle(2).zero == scale);
    CHECK(has(again.ask("GET /api/status"), "\"calibrated\":true"));
    CHECK(again.machine.node().head().nozzle(1).zero == again.setup.head.pressure_zero);
    // the settings written by hand since then win over what was kept
    Rig changed(cfg + "pressure_zero = 123\n", [&](TwinBoard& b) { b.calibration = kept; });
    CHECK(changed.machine.node().head().nozzle(2).zero == 123);
    CHECK(!changed.machine.node().head().calibrated());
}

TEST(a_stall_releases_the_motors_and_refuses_every_move_until_a_restart) {
    Rig rig(std::string(kWired) + "pin_motor_diag = 9\n");
    rig.board.inputs[9] = true;
    rig.confirm();
    rig.ask("POST /api/z?n=1&mm=20");
    rig.run(2);
    CHECK(rig.machine.motor_fault());
    CHECK(rig.board.outputs[18]);  // disabled
    CHECK(has(rig.ask("POST /api/z?n=1&mm=25"), "motor_fault"));
}

TEST(after_a_restart_a_nozzle_left_low_is_not_taken_for_raised) {
    {
        Rig before(kWired);
        before.confirm();
        CHECK(has(before.ask("POST /api/z?n=1&mm=5"), "200 OK"));
        before.run(5);
        CHECK(before.board.position[38] == -2800);  // nozzle 1 is left 35 mm down
    }
    Rig rig(kWired);                       // the node restarts: the nozzle is still down and nothing tells it
    CHECK(!rig.board.outputs[43]);         // the line of the lifted nozzles stays inactive
    CHECK(rig.board.outputs[18]);          // the drivers stay released: a person can lift the nozzle by hand
    CHECK(has(rig.ask("GET /api/status"), "\"xy_clear\":false"));
    CHECK(has(rig.ask("POST /api/xy?moving=1"), "not_parked"));
    CHECK(has(rig.ask("POST /api/z?n=1&mm=35"), "not_parked"));
    CHECK(has(rig.ask("POST /api/rotate?n=1&deg=90"), "not_parked"));
    rig.board.part[0] = true;              // a part can still be taken, but not released: the release height cannot be judged
    CHECK(has(rig.ask("POST /api/nozzle/pick?n=1"), "\"why\":\"held\""));
    CHECK(has(rig.ask("POST /api/nozzle/place?n=1"), "not_parked"));
    rig.run(300);                          // the server is lost: the safe state moves nothing either
    CHECK(rig.board.position.empty());
    CHECK(!rig.board.outputs[43]);
}

TEST(a_person_confirms_the_parked_nozzles_at_each_start) {
    Rig rig(kWired);
    CHECK(has(rig.ask("GET /api/status"), "\"parked\":false"));
    CHECK(has(rig.ask("POST /api/parked", "a-wrong-token"), "401"));
    CHECK(!rig.board.outputs[43]);
    CHECK(has(rig.ask("POST /api/parked"), "200 OK"));
    rig.run(1);
    CHECK(has(rig.ask("GET /api/status"), "\"parked\":true"));
    CHECK(rig.board.outputs[43]);
    CHECK(!rig.board.outputs[18]);         // the drivers are enabled now
    CHECK(has(rig.ask("POST /api/xy?moving=1"), "200 OK"));
}

TEST(the_parked_nozzles_are_not_confirmed_while_the_stop_button_holds_the_node) {
    Rig rig(std::string(kWired) + "stop_input = nc\nstop_pin = 9\n");
    CHECK(has(rig.ask("POST /api/parked"), "safe_state"));
    CHECK(rig.board.outputs[18]);
    CHECK(!rig.board.outputs[43]);
}

TEST(a_person_at_the_panel_confirms_the_parked_nozzles) {
    Rig rig(kWired);
    ParkedBox box;
    rig.machine.attach(&box);
    const auto turn = [&] { rig.machine.run_once(); };
    CHECK(std::string(confirm_parked_from_panel(box, true, turn).error) == "machine_off");
    rig.run(1);
    CHECK(box.motors);
    CHECK(!box.parked);
    CHECK(std::string(confirm_parked_from_panel(box, false, turn).error) == "not_confirmed");
    rig.run(1);
    CHECK(!box.parked);
    CHECK(!rig.board.outputs[43]);
    CHECK(confirm_parked_from_panel(box, true, turn).status == 200);
    rig.run(1);
    CHECK(box.parked);
    CHECK(rig.board.outputs[43]);
    CHECK(!rig.board.outputs[18]);
}

TEST(the_panel_does_not_confirm_while_a_physical_stop_holds_the_node) {
    Rig rig(std::string(kWired) + "stop_input = nc\nstop_pin = 9\n");
    ParkedBox box;
    rig.machine.attach(&box);
    rig.run(1);
    CHECK(box.latched);
    const PanelAnswer answer = confirm_parked_from_panel(box, true, [&] { rig.machine.run_once(); });
    CHECK(answer.status == 409);
    CHECK(std::string(answer.error) == "safe_state");
    CHECK(!box.parked);
    CHECK(rig.board.outputs[18]);
}

TEST(a_confirmation_the_machine_did_not_take_is_never_carried_out_later) {
    Rig rig(kWired);
    ParkedBox box;
    rig.machine.attach(&box);
    rig.run(1);
    CHECK(std::string(confirm_parked_from_panel(box, true, [] {}, 3).error) == "busy");
    rig.run(5);
    CHECK(!box.parked);
    CHECK(!rig.board.outputs[43]);
}

TEST(a_long_order_tells_the_watchdog_that_the_task_of_the_machine_is_alive) {
    Rig rig(kWired);
    rig.confirm();
    const int before = rig.board.alive_calls;
    rig.ask("POST /api/selftest");
    CHECK(rig.board.alive_calls > before + 1);
}

TEST(a_full_duty_keeps_a_pwm_output_always_on) {
    CHECK(pwm_duty(0) == 0u);
    CHECK(pwm_duty(50) == 512u);
    CHECK(pwm_duty(100) == 1024u);
}

TEST(a_restart_waits_for_a_busy_machine_up_to_a_limit) {
    CHECK(!restart_must_wait(false, 0, 120000));
    CHECK(restart_must_wait(true, 1000, 120000));
    CHECK(!restart_must_wait(true, 120000, 120000));  // a task that hangs must not put a restart off for ever
    CHECK(restart_must_wait(true, 3600000, 0));
}

TEST(a_silent_server_switches_off_what_runs) {
    Rig rig(kWired);
    rig.ask("POST /api/light?up=80");
    rig.run(1);
    CHECK(rig.board.pwm[16] == 80);
    rig.run(300);  // three seconds with no word from the server
    CHECK(rig.board.pwm[16] == 0);
    CHECK(!rig.board.outputs[4]);
}

TEST(a_stop_button_on_its_pin_stops_the_node) {
    Rig rig(std::string(kWired) + "stop_input = nc\nstop_pin = 3\n");
    CHECK(!rig.setup.ok());  // a strapping pin is not a stop pin
    Rig ok(std::string(kWired) + "stop_input = nc\nstop_pin = 9\n");
    CHECK(ok.setup.ok());
    CHECK(ok.machine.node().head().stop_latched());  // the loop reads open through the pull-up until the button closes it
    CHECK(has(ok.ask("POST /api/nozzle/pick?n=1"), "safe_state"));
    CHECK(!ok.board.outputs[5]);
}

TEST(an_output_that_does_not_follow_is_held_and_counted) {
    Rig rig(kWired);
    rig.board.stuck[5] = 0;
    CHECK(has(rig.ask("GET /api/status"), "\"output_faults\":0"));
    rig.ask("POST /api/nozzle/pick?n=1");
    CHECK(rig.machine.output_faults() > 0);
    rig.run(2);
    CHECK(!has(rig.ask("GET /api/status"), "\"output_faults\":0"));
}

TEST(the_bytes_for_a_driver_carry_their_check_and_their_register) {
    const motor_uart::Datagram d = motor_uart::write_datagram(2, motor_uart::kRegSgthrs, 0x01020304u);
    CHECK(d[0] == 0x05 && d[1] == 2 && d[2] == 0xC0 && d[3] == 1 && d[4] == 2 && d[5] == 3 && d[6] == 4);
    // the same check written another way: the bits of every byte reversed and then the usual CRC-8 from the highest bit
    std::uint8_t crc = 0;
    for (int i = 0; i < 7; ++i) {
        std::uint8_t reversed = 0;
        for (int b = 0; b < 8; ++b)
            if (d[static_cast<std::size_t>(i)] & (1 << b)) reversed = static_cast<std::uint8_t>(reversed | (0x80 >> b));
        crc ^= reversed;
        for (int b = 0; b < 8; ++b) crc = static_cast<std::uint8_t>((crc & 0x80) ? ((crc << 1) ^ 0x07) : (crc << 1));
    }
    CHECK(d[7] == crc);
    CHECK(motor_uart::mres_code(256) == 0 && motor_uart::mres_code(16) == 4 && motor_uart::mres_code(1) == 8 && motor_uart::mres_code(5) == -1);
    CHECK(motor_uart::driver_setup(0, 16, 30, 10).size() == 5u);
    CHECK(motor_uart::driver_setup(0, 16, 30, 0).size() == 4u);
}

TEST(the_settings_of_the_panel_keep_the_machine_off_and_never_give_its_token_back) {
    namespace config = eh3d::config;
    config::Settings s = config::default_settings("a1b2c3");
    CHECK(!s.machine.enabled);
    // a new node on Wi-Fi has no way in yet, and load() refuses any document until it has one
    s.sta.enabled = true;
    s.sta.ssid = "workshop";
    s.sta.password = "sample-passphrase";
    config::Settings out;
    config::Problems problems;
    CHECK(!config::load("{\"machine\":{\"enabled\":true}}", s, out, problems));
    CHECK(!config::load("{\"machine\":{\"config\":\"pin_pump = 19\"}}", s, out, problems));
    problems.clear();   // load() adds to the list, so each call that is expected to work starts with an empty one
    CHECK(config::load("{\"machine\":{\"enabled\":true,\"token\":\"a-test-token\",\"config\":\"pin_pump = 4\"}}", s, out, problems));
    CHECK(out.machine.enabled);
    CHECK(config::to_json(out, false).find("a-test-token") == std::string::npos);
    CHECK(config::to_json(out, false).find("\"token_set\":true") != std::string::npos);
    config::Settings again;
    CHECK(config::load(config::to_json(out, true), s, again, problems));
    CHECK(again.machine.config == "pin_pump = 4" && again.machine.token == "a-test-token");
}

TEST(a_physical_stop_is_still_latched_after_a_restart) {
    const std::string text = std::string(kWired) + "stop_input = nc\nstop_pin = 9\n";
    Rig before(text, [](TwinBoard& b) { b.inputs[9] = false; });   // the loop is closed
    before.run(1);
    before.board.inputs[9] = true;                                 // the button is pressed and let go
    before.run(1);
    before.board.inputs[9] = false;
    before.run(10);
    const int held = before.board.held;
    Rig rig(text, [held](TwinBoard& b) { b.inputs[9] = false; b.held = held; });
    CHECK(has(rig.ask("GET /api/status"), "\"stop_latched\":true"));
    CHECK(has(rig.ask("POST /api/nozzle/pick?n=1"), "safe_state"));
    CHECK(!rig.board.outputs[5]);
}

TEST(the_safe_state_is_still_there_after_a_restart) {
    Rig before(kWired);
    before.run(300);                                               // the server is lost
    const int held = before.board.held;
    Rig rig(kWired, [held](TwinBoard& b) { b.held = held; });
    CHECK(has(rig.ask("GET /api/status"), "\"safe\":true"));
    CHECK(has(rig.ask("POST /api/nozzle/pick?n=1"), "safe_state"));
}

TEST(a_stall_is_said_in_the_status_and_the_height_is_not_taken_for_known) {
    Rig rig(std::string(kWired) + "pin_motor_diag = 9\n");
    rig.board.inputs[9] = true;
    rig.confirm();
    rig.ask("POST /api/z?n=1&mm=20");
    rig.run(400);
    const std::string status = rig.ask("GET /api/status");
    CHECK(has(status, "\"motor_fault\":true"));
    CHECK(has(status, "HDN-M01"));
    CHECK(has(status, "\"parked\":false"));
    CHECK(has(status, "\"xy_clear\":false"));
    CHECK(has(rig.ask("POST /api/parked"), "motor_fault"));
}

TEST(a_stall_with_the_last_steps_is_not_answered_as_done) {
    Rig rig(std::string(kWired) + "pin_motor_diag = 9\n", [](TwinBoard& b) { b.diag_pin = 9; b.diag_after = 800; });
    rig.confirm();
    CHECK(has(rig.ask("POST /api/z?n=1&mm=30"), "motor_fault"));
}

TEST(a_stall_threshold_writes_the_register_that_arms_it_and_needs_the_pin_that_says_it) {
    Rig rig(std::string(kWired) + "pin_motor_diag = 9\nmotor_stall_threshold = 10\n");
    CHECK(rig.board.uart.size() == 4u * 5u * 8u);
    bool armed = false;
    for (std::size_t i = 0; i + 7 < rig.board.uart.size(); i += 8)
        if (rig.board.uart[i + 2] == (0x14 | 0x80)) armed = true;
    CHECK(armed);
    CHECK(refused("motor_stall_threshold = 10\n", "motor_stall_threshold"));
}

TEST(a_sensor_that_reads_vacuum_at_rest_does_not_say_that_a_part_is_held) {
    Rig rig(kWired);
    rig.board.forced_kpa[0] = 60.0;
    rig.run(5);
    const std::string answer = rig.ask("POST /api/nozzle/pick?n=1");
    CHECK(has(answer, "vacuum_at_rest"));
    CHECK(!rig.board.outputs[5]);
}

TEST(a_place_whose_vacuum_does_not_fall_is_not_answered_as_placed) {
    Rig rig(kWired);
    rig.confirm();
    rig.board.part[0] = true;
    CHECK(has(rig.ask("POST /api/nozzle/pick?n=1"), "\"why\":\"held\""));
    CHECK(has(rig.ask("POST /api/z?n=1&mm=3"), "200 OK"));
    rig.board.forced_kpa[0] = 70.0;                                // the valve stays open
    const std::string answer = rig.ask("POST /api/nozzle/place?n=1");
    CHECK(has(answer, "409"));
    CHECK(has(answer, "not_released"));
    CHECK(has(answer, "HEAD-V03"));
}

TEST(without_its_own_height_motor_a_nozzle_does_not_take_a_part_it_cannot_release) {
    std::string text = kWired;
    text.replace(text.find("motors_start_parked = 1"), 23, "motors_start_parked = 0");
    Rig rig(text);
    CHECK(has(rig.ask("POST /api/nozzle/pick?n=1"), "no_motor"));
    CHECK(!rig.board.outputs[5]);
}

TEST(a_second_stop_without_a_token_inside_the_gap_still_stops) {
    Rig rig(kWired);
    rig.confirm();
    rig.board.requests.push_back(request("POST /api/stop", ""));
    rig.board.requests.push_back(request("POST /api/z?n=1&mm=20"));
    rig.board.requests.push_back(request("POST /api/stop", ""));   // arrives while the nozzle goes down
    rig.run(100);
    CHECK(rig.board.position[38] > -800);                          // the whole way is 1600 steps
}

TEST(the_calibration_of_one_sensor_leaves_the_others_as_they_were) {
    Rig rig(std::string(kWired) + "calibration_enabled = 1\n");
    rig.board.forced_kpa[0] = 10.0;
    rig.board.forced_kpa[1] = 50.0;
    rig.run(10);
    CHECK(has(rig.ask("POST /api/vacuum/calibrate?n=2&kind=scale&kpa=5"), "200 OK"));
    rig.run(10);
    CHECK(has(rig.ask("GET /api/nozzle?n=1"), "\"kpa\":10."));
    CHECK(has(rig.ask("GET /api/nozzle?n=2"), "\"kpa\":5."));
}

TEST(the_machine_says_that_it_is_busy_while_a_restart_would_drop_something) {
    Rig rig(kWired);
    ParkedBox box;
    rig.machine.attach(&box);
    rig.run(2);
    CHECK(!box.busy);
    rig.board.part[0] = true;
    CHECK(has(rig.ask("POST /api/nozzle/pick?n=1"), "\"why\":\"held\""));
    rig.run(2);
    CHECK(box.busy);
}

int main() { return check::run_all("machine"); }
