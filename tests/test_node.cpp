// =============================================================================
// EH3D-NODE-PNP-HEAD - tests/test_node.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-PNP-HEAD - tests/test_node.cpp: the words of the node on the network, its token, and the page of the contract, which this test reads and compares with what the node
// answers, so that the page cannot go stale.
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "../core/head_node.hpp"
#include "../core/head_selftest.hpp"
#include "check.hpp"

using namespace pnp_head;

#ifndef PNP_HEAD_ROOT
#error "PNP_HEAD_ROOT must be the folder of the repository"
#endif

namespace {

struct Rig {
    Settings s;
    SimPlant plant;
    Node node;
    explicit Rig(Settings in, std::uint32_t seed = 3) : s(in), plant(s, seed), node(s, plant) {
        plant.attach(&node.head());
        node.start();
    }
    Response get(const std::string& target, bool with_token = true) { return node.handle("GET " + target + " HTTP/1.1", with_token ? "tok" : ""); }
    Response post(const std::string& target, bool with_token = true) { return node.handle("POST " + target + " HTTP/1.1", with_token ? "tok" : ""); }
};

Settings with_token() {
    Settings s;
    s.token = "tok";
    return s;
}

bool parse(const std::string& text, eh3d::json::Value& v) { return eh3d::json::parse(text, v); }

std::string read_file(const std::string& rel) {
    std::ifstream in(std::string(PNP_HEAD_ROOT) + "/" + rel, std::ios::binary);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

std::set<std::string> keys_of_section(const std::string& page, const std::string& heading) {
    std::set<std::string> keys;
    std::size_t at = page.find(heading);
    if (at == std::string::npos) return keys;
    std::size_t end = page.find("\n## ", at + heading.size());
    std::istringstream in(page.substr(at, end == std::string::npos ? std::string::npos : end - at));
    std::string line;
    while (std::getline(in, line)) {
        if (line.rfind("| `", 0) != 0) continue;
        std::size_t close = line.find('`', 3);
        if (close != std::string::npos) keys.insert(line.substr(3, close - 3));
    }
    return keys;
}

std::set<std::string> codes_in(const std::string& page, const std::string& prefix, std::size_t length) {
    std::set<std::string> codes;
    for (std::size_t at = page.find(prefix); at != std::string::npos; at = page.find(prefix, at + 1)) {
        if (at + length <= page.size()) codes.insert(page.substr(at, length));
    }
    return codes;
}

}  // namespace

TEST(the_status_is_always_answered_and_is_valid_json) {
    Rig r(with_token());
    Response a = r.get("/api/status", false);
    CHECK(a.status == 200);
    eh3d::json::Value v;
    CHECK(parse(a.body, v) && v.is_object());
    CHECK(v.string_or("node", "") == "pnp-head");
    CHECK(v.string_or("version", "") == kVersion);
    CHECK(v.integer_or("nozzle_count", 0, 0, 10) == 2);
    CHECK(v.string_or("selfcheck", "") == "ok" && !v.bool_or("safe", true) && !v.bool_or("pump", true));
    const eh3d::json::Value* nozzles = v.get("nozzles");
    CHECK(nozzles != nullptr && nozzles->is_array() && nozzles->items.size() == 2);
    CHECK(nozzles->items[0].string_or("phase", "") == "idle");
}

TEST(a_node_without_a_token_refuses_everything_that_moves_and_says_so) {
    Settings s;
    Rig r(s);
    CHECK(r.post("/api/nozzle/pick?n=1").status == 401);
    CHECK(r.post("/api/z?n=1&mm=10").status == 401);
    CHECK(r.node.handle("POST /api/stop?token= HTTP/1.1", "").status == 200);   // a stop needs no token (open_stop): it only makes the node safer
    CHECK(r.get("/api/nozzle?n=1").status == 401);
    eh3d::json::Value v;
    CHECK(parse(r.get("/api/status", false).body, v));
    CHECK(v.string_or("selfcheck", "") == "warn" && v.string_or("selfcheck_codes", "").find("HDN-S01") != std::string::npos);
    CHECK(!r.node.head().pump());
}

TEST(the_token_goes_only_in_the_header_and_a_wrong_one_is_refused) {
    Rig r(with_token());
    CHECK(r.node.handle("GET /api/nozzle?n=1 HTTP/1.1", "tok").status == 200);
    CHECK(r.node.handle("GET /api/nozzle?n=1&token=tok HTTP/1.1", "").status == 401);   // the right token in the address is not taken
    CHECK(r.node.handle("GET /api/nozzle?n=1 HTTP/1.1", "tokk").status == 401);
    CHECK(r.node.handle("GET /api/nozzle?n=1 HTTP/1.1", "to").status == 401);
    CHECK(r.node.handle("GET /api/nozzle?n=1 HTTP/1.1", "").status == 401);
    CHECK(r.node.handle("GET /api/nozzle?n=1&token=nope HTTP/1.1", "").status == 401);
}

TEST(a_source_that_sends_wrong_tokens_is_refused_for_a_while_and_the_wait_doubles) {
    Rig r(with_token());
    const std::string line = "GET /api/nozzle?n=1 HTTP/1.1";
    const std::uint32_t a = 11, b = 22;
    for (int i = 0; i < 5; ++i) CHECK(r.node.handle(line, "wrong-token", a).status == 401);   // five wrong tokens: the fifth is the last one that is looked at
    CHECK(r.node.handle(line, "tok", a).status == 429);                    // refused: the right token does not tell a guess from the answer
    CHECK(r.node.handle(line, "tok", b).status == 200);                    // another source is not touched
    CHECK(r.node.handle("GET /api/status HTTP/1.1", "", a).status == 200);  // the status is public
    r.node.step(1010);                                                     // the first wait is a second
    CHECK(r.node.handle(line, "wrong-token", a).status == 401);            // looked at again: wrong, and the wait is now two seconds
    CHECK(r.node.handle(line, "tok", a).status == 429);
    r.node.step(1500);
    CHECK(r.node.handle(line, "tok", a).status == 429);
    r.node.step(600);
    CHECK(r.node.handle(line, "tok", a).status == 200);                    // the right token puts the source back
    for (int i = 0; i < 4; ++i) CHECK(r.node.handle(line, "wrong-token", a).status == 401);
    CHECK(r.node.handle(line, "tok", a).status == 200);                    // four wrong ones after a right one are not five
}

TEST(a_refused_source_can_still_stop_the_node_and_a_brake_of_zero_tries_never_refuses) {
    Rig r(with_token());
    const std::uint32_t a = 5;
    for (int i = 0; i < 5; ++i) r.node.handle("GET /api/nozzle?n=1 HTTP/1.1", "wrong-token", a);
    CHECK(r.node.handle("GET /api/nozzle?n=1 HTTP/1.1", "tok", a).status == 429);
    CHECK(r.node.handle("POST /api/stop HTTP/1.1", "", a).status == 200);   // a stop is taken whoever sends it
    CHECK(r.node.handle("POST /api/z?n=1&mm=10 HTTP/1.1", "", a).status == 429);
    Settings off = with_token();
    off.token_brake_tries = 0;
    Rig q(off);
    for (int i = 0; i < 40; ++i) CHECK(q.node.handle("GET /api/nozzle?n=1 HTTP/1.1", "wrong-token", a).status == 401);
    CHECK(q.node.handle("GET /api/nozzle?n=1 HTTP/1.1", "tok", a).status == 200);
    // with the stop that needs the token, a refused source cannot stop either
    Settings closed = with_token();
    closed.open_stop = false;
    Rig c(closed);
    for (int i = 0; i < 5; ++i) c.node.handle("GET /api/nozzle?n=1 HTTP/1.1", "wrong-token", a);
    CHECK(c.node.handle("POST /api/stop HTTP/1.1", "", a).status == 429);
    CHECK(c.node.handle("POST /api/stop HTTP/1.1", "", 99).status == 401);
}

TEST(a_stop_with_no_token_is_taken_at_a_limited_rate_and_does_not_keep_the_link) {
    Rig r(with_token());
    CHECK(r.node.handle("POST /api/stop HTTP/1.1", "").status == 200);
    CHECK(r.node.handle("POST /api/stop HTTP/1.1", "").status == 429);   // two in less than the gap (250 ms)
    r.node.step(260);
    CHECK(r.node.handle("POST /api/stop HTTP/1.1", "").status == 200);
    CHECK(r.node.handle("POST /api/stop HTTP/1.1", "tok").status == 200);   // with the token there is no limit
    CHECK(r.node.handle("POST /api/stop HTTP/1.1", "tok").status == 200);
    CHECK(r.node.handle("GET /api/stop HTTP/1.1", "").status == 401);       // only the POST of the stop is open
    CHECK(r.node.handle("POST /api/z?n=1&mm=5 HTTP/1.1", "").status == 401);
    Settings unlimited = with_token();
    unlimited.open_stop_gap_ms = 0;
    Rig f(unlimited);
    for (int i = 0; i < 5; ++i) CHECK(f.node.handle("POST /api/stop HTTP/1.1", "").status == 200);
    Settings closed = with_token();
    closed.open_stop = false;
    Rig c(closed);
    CHECK(c.node.handle("POST /api/stop HTTP/1.1", "").status == 401);
    CHECK(c.node.handle("POST /api/stop HTTP/1.1", "tok").status == 200);
    // a stop with no token does not make the head believe that the server was heard: the silence of the server goes on counting
    Rig s(with_token());
    s.node.step(1500);
    CHECK(s.node.handle("POST /api/stop HTTP/1.1", "").status == 200);
    s.node.step(700);   // 2200 ms since the start, the only thing heard in between had no token
    CHECK(s.node.head().safe());
}

TEST(a_bad_request_is_a_400_with_the_word_that_is_wrong) {
    Rig r(with_token());
    eh3d::json::Value v;
    Response a = r.post("/api/nozzle/pick?n=9");
    CHECK(a.status == 400 && parse(a.body, v) && v.string_or("key", "") == "n");
    CHECK(r.post("/api/nozzle/pick").status == 400);
    CHECK(r.post("/api/nozzle/pick?n=0").status == 400);
    Response b = r.post("/api/light?up=200");
    CHECK(b.status == 400 && parse(b.body, v) && v.string_or("key", "") == "up");
    Response c = r.post("/api/vacuum/calibrate?n=1&kind=other");
    CHECK(c.status == 400 && parse(c.body, v) && v.string_or("key", "") == "kind");
    Response d = r.post("/api/vacuum/calibrate?n=1&kind=scale");
    CHECK(d.status == 400 && parse(d.body, v) && v.string_or("key", "") == "kpa");
    Response e = r.post("/api/z?n=1");
    CHECK(e.status == 400 && parse(e.body, v) && v.string_or("key", "") == "mm");
    CHECK(r.node.handle("nonsense", "tok").status == 400);
    CHECK(r.node.handle("GET  HTTP/1.1", "tok").status == 400);
}

TEST(unknown_paths_and_wrong_verbs) {
    Rig r(with_token());
    CHECK(r.get("/api/nothing").status == 404);
    CHECK(r.get("/api/nozzle/pick?n=1").status == 405);
    CHECK(r.post("/api/status").status == 405);
    CHECK(r.post("/api/nozzle?n=1").status == 405);
}

TEST(the_calibration_is_refused_by_default_with_the_reason) {
    Rig r(with_token());
    eh3d::json::Value v;
    Response a = r.post("/api/vacuum/calibrate?n=1&kind=zero");
    CHECK(a.status == 409 && parse(a.body, v) && v.string_or("why", "") == "disabled");
    Settings s = with_token();
    s.calibration_enabled = true;
    Rig q(s);
    q.node.step(200);
    CHECK(q.post("/api/vacuum/calibrate?n=1&kind=zero").status == 200);
    CHECK(parse(q.get("/api/status", false).body, v) && v.bool_or("calibrated", false) && v.bool_or("calibration_allowed", false));
    CHECK(v.string_or("selfcheck_codes", "").find("HDN-C01") != std::string::npos && v.string_or("selfcheck", "") == "ok");
}

TEST(a_nozzle_that_holds_a_fault_and_a_safe_head_show_in_the_check) {
    Rig r(with_token());
    r.plant.crazy[0] = true;
    r.node.step(100);
    eh3d::json::Value v;
    CHECK(parse(r.get("/api/status", false).body, v));
    CHECK(v.string_or("selfcheck", "") == "warn" && v.string_or("selfcheck_codes", "").find("HDN-F01") != std::string::npos);
    Rig q(with_token());
    q.node.step(static_cast<std::uint32_t>(q.s.link_lost_ms) + 500);
    CHECK(parse(q.get("/api/status", false).body, v));
    CHECK(v.bool_or("safe", false) && v.string_or("safe_reason", "") == "server_lost" && v.string_or("safe_code", "") == "HEAD-L01" && v.string_or("selfcheck", "") == "fail");
}

TEST(the_status_words_are_the_words_of_the_page_of_the_contract) {
    std::string page = read_file("docs/CONTRACT.md");
    CHECK(!page.empty());
    Rig r(with_token());
    eh3d::json::Value v;
    CHECK(parse(r.get("/api/status", false).body, v));
    std::set<std::string> in_status(v.names.begin(), v.names.end());
    CHECK(in_status == keys_of_section(page, "## `GET /api/status`"));
    const eh3d::json::Value* nozzles = v.get("nozzles");
    CHECK(nozzles != nullptr && !nozzles->items.empty());
    std::set<std::string> in_nozzle(nozzles->items[0].names.begin(), nozzles->items[0].names.end());
    CHECK(in_nozzle == keys_of_section(page, "## `GET /api/nozzle?n=N`"));
    eh3d::json::Value one;
    CHECK(parse(r.get("/api/nozzle?n=1").body, one));
    CHECK(std::set<std::string>(one.names.begin(), one.names.end()) == in_nozzle);
}

TEST(every_code_is_in_the_page_and_every_code_of_the_page_exists) {
    std::string page = read_file("docs/CONTRACT.md");
    std::set<std::string> node_codes, fault_codes;
    for (const char* c : Node::all_codes()) node_codes.insert(c);
    for (const char* c : all_fault_codes()) fault_codes.insert(c);
    CHECK(node_codes == codes_in(page, "HDN-", 7));
    std::set<std::string> alarm_codes;
    for (const char* c : all_alarm_codes()) alarm_codes.insert(c);
    std::set<std::string> every = fault_codes;
    every.insert(alarm_codes.begin(), alarm_codes.end());
    for (const char* c : all_selftest_codes()) every.insert(c);   // the codes of the self-check at the start are on the page too
    CHECK(every == codes_in(page, "HEAD-", 8));   // the faults, the alarms and the self-check are the codes of the page
    for (Alarm a : {Alarm::VacuumNotReached, Alarm::PartLost, Alarm::SensorRange, Alarm::SensorFrozen}) CHECK(alarm_codes.count(alarm_code(a)) == 1);
    for (Fault f : {Fault::VacuumLost, Fault::PumpOverrun, Fault::SensorFault, Fault::SensorFrozen}) CHECK(fault_codes.count(fault_code(f)) == 1);
    for (const char* c : Node::all_codes()) CHECK(std::string(Node::severity(c)).size() > 0);
}

TEST(every_route_and_every_refusal_is_in_the_page) {
    std::string page = read_file("docs/CONTRACT.md");
    for (const char* route : {"/api/status", "/api/nozzle?n=N", "/api/nozzle/pick", "/api/nozzle/place", "/api/nozzle/blow", "/api/z", "/api/rotate", "/api/light", "/api/stop", "/api/ack",
                              "/api/parked", "/api/vacuum/calibrate", "/api/xy", "/api/actuator", "/api/dispenser", "/api/dispenser/pulse", "/api/dispenser/prime", "/api/dispenser/stop", "/api/selftest"})
        CHECK(page.find(route) != std::string::npos);
    for (const char* why : {"bad_nozzle", "out_of_range", "safe_state", "fault", "busy", "not_holding", "holding", "interlock_release_high", "interlock_rotate_low", "disabled", "still_active",
                            "no_reading", "bad_reading", "vacuum_not_reached", "held", "placed", "not_analog", "interlock_xy_nozzle_low", "interlock_xy_moving",
                            "part_lost", "sensor_out_of_range", "sensor_frozen", "not_parked", "not_configured", "bad_argument", "timed_out", "no_priming", "bad_actuator"})
        CHECK(page.find(std::string("`") + why + "`") != std::string::npos);
}

TEST(the_check_of_the_head_runs_only_when_it_is_asked_for_and_only_with_the_token) {
    Settings s = with_token();
    s.link_lost_ms = 600000;   // the check lasts longer than the default watch; a real caller keeps being heard while it runs
    Rig r(s);
    r.node.step(100);
    CHECK(!r.node.head().pump());   // nothing is opened at the start
    CHECK(r.post("/api/selftest", false).status == 401);
    CHECK(r.get("/api/selftest").status == 405);
    Response a = r.post("/api/selftest");
    CHECK(a.status == 200);
    eh3d::json::Value v;
    CHECK(parse(a.body, v));
    CHECK(v.bool_or("ran", false) && v.bool_or("ok", false) && v.bool_or("lights_ok", false) && v.string_or("why", "") == "ok");
    const eh3d::json::Value* checks = v.get("checks");
    CHECK(checks != nullptr && checks->is_array() && checks->items.size() == 2);
    CHECK(checks->items[0].string_or("result", "") == "ok" && checks->items[0].string_or("code", "") == "none");
    CHECK(!r.node.head().pump() && !r.node.head().nozzle(1).valve && !r.node.head().nozzle(2).valve);
    Rig q(with_token());
    q.node.step(static_cast<std::uint32_t>(q.s.link_lost_ms) + 500);
    a = q.node.handle("POST /api/selftest HTTP/1.1", "tok");
    CHECK(a.status == 409);
    CHECK(parse(a.body, v) && !v.bool_or("ran", true) && v.string_or("why", "") == "safe_state");
}

TEST(the_version_of_the_firmware_is_the_one_of_the_manifest) {
    eh3d::json::Value m;
    CHECK(parse(read_file("eh3d.project.json"), m));
    CHECK(m.string_or("version", "?") == std::string(kVersion));
}

TEST(the_status_says_the_link_time_of_the_settings_with_or_without_the_token) {
    eh3d::json::Value v;
    Rig d(with_token());
    CHECK(parse(d.get("/api/status", false).body, v) && v.integer_or("link_lost_ms", 0, 0, 700000) == 2000);
    Settings s;
    CHECK(parse_settings("link_lost_ms = 7500\n", s).empty());
    s.token = "tok";
    Rig r(s);
    CHECK(parse(r.get("/api/status", false).body, v) && v.integer_or("link_lost_ms", 0, 0, 700000) == 7500);
    CHECK(parse(r.get("/api/status").body, v) && v.integer_or("link_lost_ms", 0, 0, 700000) == 7500);
    // a value that is refused leaves the default, and the default is what is said; a head without a token says it too
    Settings refused;
    CHECK(!parse_settings("link_lost_ms = 100\n", refused).empty());
    Rig n(refused);
    CHECK(parse(n.get("/api/status", false).body, v) && v.integer_or("link_lost_ms", 0, 0, 700000) == 2000);
}

TEST(the_link_time_of_the_status_is_the_time_the_head_keeps) {
    Settings s = with_token();
    s.link_lost_ms = 6000;
    Rig r(s);
    eh3d::json::Value v;
    CHECK(parse(r.get("/api/status", false).body, v));
    const std::uint32_t said = static_cast<std::uint32_t>(v.integer_or("link_lost_ms", 0, 0, 700000));
    CHECK(said == 6000u);
    r.node.step(said - 500);
    CHECK(!r.node.head().safe());
    CHECK(r.get("/api/status", false).status == 200);  // without the token: it does not keep the link
    r.node.step(1000);
    CHECK(r.node.head().safe() && r.node.head().safe_reason() == std::string("server_lost"));
}

TEST(a_move_cut_by_the_safe_state_is_not_answered_as_done) {
    Settings s = with_token();
    s.z_speed_mm_s = 1.0;      // forty millimetres take forty seconds: far longer than link_lost_ms
    s.rot_speed_deg_s = 10.0;  // and half a turn takes eighteen
    Rig r(s);
    eh3d::json::Value v;
    Response down = r.post("/api/z?n=1&mm=0");
    CHECK(down.status == 409 && parse(down.body, v) && !v.bool_or("ok", true) && v.string_or("why", "") == "safe_state");
    CHECK(r.node.head().safe() && r.node.head().nozzle(1).z > 0.0);
    Rig q(s);
    Response turn = q.post("/api/rotate?n=1&deg=180");
    CHECK(turn.status == 409 && parse(turn.body, v) && !v.bool_or("ok", true) && v.string_or("why", "") == "safe_state");
    CHECK(q.node.head().nozzle(1).a < 180.0);
}

TEST(a_move_that_arrives_is_answered_as_done) {
    Rig r(with_token());
    eh3d::json::Value v;
    for (const char* target : {"/api/z?n=1&mm=10.5", "/api/z?n=1&mm=10.5", "/api/z?n=1&mm=40", "/api/rotate?n=1&deg=-33.3", "/api/rotate?n=1&deg=179.9"}) {
        Response a = r.post(target);
        CHECK(a.status == 200 && parse(a.body, v) && v.bool_or("ok", false) && v.string_or("why", "") == "ok");
    }
}

namespace {

// A server that goes on asking while the node is busy: a read with the token every `every_ms`, until `until_ms` of the simulated clock. The clock can also jump once, as when the
// task that runs the head does not get to run for a while.
struct LinkedPlant : SimPlant {
    using SimPlant::SimPlant;
    Node* node = nullptr;
    std::uint32_t every_ms = 500;
    std::uint32_t until_ms = 0xffffffffu;
    std::string bearer = "tok";
    std::uint32_t stall_at_ms = 0, stall_ms = 0;  // 0: never
    std::uint32_t order_at_ms = 0;                // when `order` is sent in the middle of a wait (0: never)
    std::string order;
    Response answer;
    std::uint32_t last = 0;
    std::uint32_t skipped = 0;

    std::uint32_t now_ms() const override { return SimPlant::now_ms() + skipped; }
    void wait(std::uint32_t ms) override {
        SimPlant::wait(ms);
        if (stall_ms != 0 && now_ms() >= stall_at_ms) { skipped += stall_ms; stall_ms = 0; }
    }
    void listen() override {
        if (order_at_ms != 0 && now_ms() >= order_at_ms) { order_at_ms = 0; answer = node->handle(order, "tok"); }
        if (now_ms() > until_ms || now_ms() - last < every_ms) return;
        last = now_ms();
        node->handle("GET /api/nozzle?n=1 HTTP/1.1", bearer);
    }
};

struct Linked {
    Settings s;
    LinkedPlant plant;
    Node node;
    explicit Linked(Settings in) : s(in), plant(s, 3), node(s, plant) {
        plant.node = &node;
        plant.attach(&node.head());
        node.start();
    }
    Response post(const std::string& target) { return node.handle("POST " + target + " HTTP/1.1", "tok"); }
};

// forty millimetres take twenty seconds and half a turn eighteen: far longer than link_lost_ms
Settings slow() {
    Settings s = with_token();
    s.z_speed_mm_s = 2.0;
    s.rot_speed_deg_s = 10.0;
    return s;
}

std::string why_of(const Response& a) {
    eh3d::json::Value v;
    return parse(a.body, v) ? v.string_or("why", "") : "";
}

}  // namespace

TEST(a_move_longer_than_the_link_watch_arrives_while_the_server_is_heard) {
    Linked r(slow());
    const std::uint32_t before = r.plant.now_ms();
    Response down = r.post("/api/z?n=1&mm=20");
    CHECK(down.status == 200 && why_of(down) == "ok");
    Response turn = r.post("/api/rotate?n=1&deg=180");
    CHECK(turn.status == 200 && why_of(turn) == "ok");
    CHECK(r.plant.now_ms() - before > 10u * static_cast<std::uint32_t>(r.s.link_lost_ms));
    CHECK(!r.node.head().safe() && r.node.head().nozzle(1).z == 20.0 && r.node.head().nozzle(1).a == 180.0);
}

TEST(a_vacuum_wait_longer_than_the_link_watch_ends_by_the_vacuum_while_the_server_is_heard) {
    Settings s = with_token();
    s.vacuum_settle_ms = 5000;
    Linked r(s);
    const std::uint32_t before = r.plant.now_ms();
    Response a = r.post("/api/nozzle/pick?n=1");
    CHECK(a.status == 409 && why_of(a) == "vacuum_not_reached");
    CHECK(r.plant.now_ms() - before >= 5000u && !r.node.head().safe());
}

TEST(a_link_lost_half_way_stops_the_move_and_the_nozzle_goes_up) {
    Linked r(slow());
    r.plant.until_ms = r.plant.now_ms() + 3000;
    Response a = r.post("/api/z?n=1&mm=0");
    CHECK(a.status == 409 && why_of(a) == "safe_state");
    CHECK(r.node.head().safe() && r.node.head().safe_reason() == "server_lost");
    CHECK(r.node.head().nozzle(1).z == r.s.z_safe_mm && r.node.head().nozzle(1).z_target == r.s.z_safe_mm);
    Linked q(slow());
    q.plant.until_ms = q.plant.now_ms() + 3000;
    Response turn = q.post("/api/rotate?n=1&deg=180");
    CHECK(turn.status == 409 && why_of(turn) == "safe_state");
    CHECK(q.node.head().nozzle(1).a < 60.0 && q.node.head().nozzle(1).a_target == q.node.head().nozzle(1).a);
}

TEST(a_link_lost_half_way_without_the_retract_stops_the_nozzle_where_it_is) {
    Settings s = slow();
    s.safe_z_retract = false;
    Linked r(s);
    r.plant.until_ms = r.plant.now_ms() + 3000;
    Response a = r.post("/api/z?n=1&mm=0");
    CHECK(a.status == 409 && why_of(a) == "safe_state");
    const double z = r.node.head().nozzle(1).z;
    CHECK(z > 25.0 && z < 35.0 && r.node.head().nozzle(1).z_target == z);
    r.node.step(2000);
    CHECK(r.node.head().nozzle(1).z == z);
}

TEST(a_link_lost_during_the_vacuum_wait_closes_the_valve_and_stops_the_pump) {
    Settings s = with_token();
    s.vacuum_settle_ms = 5000;
    Linked r(s);
    r.plant.until_ms = r.plant.now_ms() + 1000;
    Response a = r.post("/api/nozzle/pick?n=1");
    CHECK(a.status == 409 && why_of(a) == "safe_state");
    CHECK(r.node.head().safe() && !r.node.head().pump() && !r.node.head().nozzle(1).valve);
}

TEST(a_task_that_hangs_ends_in_the_safe_state_even_if_the_server_asks_right_after) {
    Linked r(slow());
    r.plant.every_ms = 100;
    r.plant.stall_at_ms = r.plant.now_ms() + 8000;
    r.plant.stall_ms = static_cast<std::uint32_t>(r.s.link_lost_ms) + 500;
    Response a = r.post("/api/z?n=1&mm=0");
    CHECK(a.status == 409 && why_of(a) == "safe_state");
    CHECK(r.node.head().safe() && r.node.head().nozzle(1).z == r.s.z_safe_mm);
}

TEST(a_read_with_a_wrong_token_during_a_move_does_not_keep_the_link) {
    Linked r(slow());
    r.plant.bearer = "nope";
    Response a = r.post("/api/z?n=1&mm=0");
    CHECK(a.status == 409 && why_of(a) == "safe_state" && r.node.head().safe());
}

TEST(during_a_wait_a_stop_is_carried_out_and_another_order_is_busy) {
    Linked r(slow());
    r.plant.order = "POST /api/light?up=50 HTTP/1.1";
    r.plant.order_at_ms = r.plant.now_ms() + 1000;
    CHECK(r.post("/api/z?n=1&mm=30").status == 200);
    CHECK(r.plant.answer.status == 409 && why_of(r.plant.answer) == "busy" && r.node.head().light_up() == 0);
    r.plant.order = "POST /api/xy?moving=0 HTTP/1.1";
    r.plant.order_at_ms = r.plant.now_ms() + 1000;
    CHECK(r.post("/api/z?n=1&mm=20").status == 200);
    CHECK(r.plant.answer.status == 200);
    r.plant.order = "POST /api/stop HTTP/1.1";
    r.plant.order_at_ms = r.plant.now_ms() + 1000;
    Response a = r.post("/api/z?n=1&mm=0");
    CHECK(r.plant.answer.status == 200);
    CHECK(a.status == 409 && why_of(a) == "not_finished" && r.node.head().nozzle(1).z > 15.0 && !r.node.head().safe());
    CHECK(r.post("/api/light?up=50").status == 200);  // the wait is over: orders are taken again
}

TEST(a_puff_cut_short_by_the_safe_state_is_not_answered_as_done) {
    Settings s = with_token();
    s.blow_ms = 2000;
    s.link_lost_ms = 500;
    Linked r(s);
    r.plant.until_ms = 0;
    Response a = r.post("/api/nozzle/blow?n=1");
    CHECK(a.status == 409 && why_of(a) == "safe_state" && !r.node.head().nozzle(1).blow);
}

// ----- orders that come late, cut short or after the safe state -----

TEST(a_silence_nobody_judged_is_judged_before_the_next_order_is_heard) {
    Rig r(with_token());
    CHECK(r.get("/api/nozzle?n=1").status == 200);
    r.plant.wait(static_cast<std::uint32_t>(r.s.link_lost_ms) + 1000);  // the task that watches did not run
    Response a = r.post("/api/z?n=1&mm=1");
    CHECK(a.status == 409);
    CHECK(r.node.head().safe());
}

TEST(a_puff_ends_also_when_the_clock_wraps_around) {
    Settings s = with_token();
    double raw[kMaxNozzles] = {0, 0, 0, 0, 0, 0};
    Head early(s);
    CHECK(early.blow(1, 0xFFFFFFF0u).ok);        // ends after the wrap
    early.tick(0xFFFFFFFAu, 10, raw);
    CHECK(early.nozzle(1).blow);                 // not ended before its time
    early.tick(0x00000050u, 10, raw);
    CHECK(!early.nozzle(1).blow);
    Head late(s);
    CHECK(late.blow(1, 0xFFFFFFA0u).ok);         // ends just before the wrap, the next look is just after it
    late.tick(0x00000004u, 10, raw);
    CHECK(!late.nozzle(1).blow && late.nozzle(1).phase == Phase::Idle);
}

TEST(a_request_line_cut_short_is_not_an_order) {
    Rig r(with_token());
    CHECK(r.node.handle("POST /api/z?n=1&mm=3", "tok").status == 400);  // cut from mm=35
    CHECK(r.node.handle("POST /api/ack", "tok").status == 400);
    CHECK(r.node.head().nozzle(1).z_target == r.s.z_max_mm);
}

TEST(a_field_named_without_a_value_is_refused_and_not_taken_as_left_out) {
    Rig r(with_token());
    r.plant.wait(static_cast<std::uint32_t>(r.s.link_lost_ms) + 1000);
    r.node.step(10);
    CHECK(r.node.head().safe());
    CHECK(r.post("/api/ack?n=").status == 400);  // not the acknowledgement of the whole head
    CHECK(r.post("/api/ack?n").status == 400);
    CHECK(r.node.head().safe());
    CHECK(r.post("/api/light?up=").status == 400);
}

TEST(the_permission_to_move_in_x_and_y_is_not_given_in_the_safe_state) {
    Rig r(with_token());
    r.plant.wait(static_cast<std::uint32_t>(r.s.link_lost_ms) + 1000);
    r.node.step(10);
    CHECK(r.node.head().safe() && r.node.head().xy_clear());
    CHECK(r.post("/api/xy?moving=1").status == 409);
    CHECK(!r.node.head().xy_moving());
    CHECK(r.post("/api/xy?moving=0").status == 200);
}

// ----- the acknowledgement of the safe state needs a server that has been there for a while -----

namespace {

/// A rig whose head has lost the server.
void lose_the_server(Rig& r) {
    r.plant.wait(static_cast<std::uint32_t>(r.s.link_lost_ms) + 1000);
    r.node.step(10);
}

/// `count` reads of the status with the token, `gap_ms` between two of them.
void read_status(Rig& r, int count, std::uint32_t gap_ms) {
    for (int i = 0; i < count; ++i) {
        if (i > 0) r.node.step(gap_ms);
        r.get("/api/status");
    }
}

std::string why_of_ack(Rig& r) {
    eh3d::json::Value v;
    const Response a = r.post("/api/ack");
    return parse(a.body, v) ? v.string_or("why", "") : "";
}

}  // namespace

TEST(an_acknowledgement_right_after_the_safe_state_is_refused_and_one_after_a_run_of_reads_clears_it) {
    Rig r(with_token());
    lose_the_server(r);
    CHECK(r.node.head().safe());
    CHECK(r.post("/api/ack").status == 409 && why_of_ack(r) == "still_active");
    read_status(r, 3, 1000);                       // three reads, but the first is only two seconds old
    CHECK(why_of_ack(r) == "still_active" && r.node.head().safe());
    r.node.step(1000);
    r.get("/api/status");
    CHECK(why_of_ack(r) == "cleared" && !r.node.head().safe());
}

TEST(a_run_of_reads_broken_by_a_gap_longer_than_the_link_watch_starts_again) {
    Rig r(with_token());
    lose_the_server(r);
    read_status(r, 3, 1000);
    r.node.step(static_cast<std::uint32_t>(r.s.link_lost_ms) + 100);
    r.get("/api/status");                          // the fourth read, after the gap: the first of a new run
    CHECK(why_of_ack(r) == "still_active" && r.node.head().safe());
    for (int i = 0; i < 3; ++i) { r.node.step(1000); r.get("/api/status"); }
    r.node.step(static_cast<std::uint32_t>(r.s.link_lost_ms) + 100);   // a good run, but the server is gone again
    CHECK(why_of_ack(r) == "still_active" && r.node.head().safe());
}

TEST(only_reads_of_the_status_with_the_token_count_for_the_acknowledgement) {
    Rig r(with_token());
    lose_the_server(r);
    for (int i = 0; i < 6; ++i) {                  // the token is heard all the time, but never in a read of the status
        r.get("/api/nozzle?n=1");
        r.post("/api/stop");
        r.post("/api/ack");
        r.get("/api/status", false);
        r.node.step(1000);
    }
    CHECK(why_of_ack(r) == "still_active" && r.node.head().safe());
}

TEST(the_reads_made_before_the_safe_state_do_not_count_for_its_acknowledgement) {
    Rig r(with_token());
    read_status(r, 6, 1000);
    lose_the_server(r);
    CHECK(r.node.head().safe() && why_of_ack(r) == "still_active");
}

TEST(the_run_asked_for_is_set_by_the_settings) {
    Settings none = with_token();
    none.ack_min_heartbeats = 0;
    none.ack_min_window_ms = 0;
    Rig off(none);
    lose_the_server(off);
    CHECK(why_of_ack(off) == "cleared");           // no run asked for: the acknowledgement alone

    Settings window = with_token();
    window.ack_min_heartbeats = 1;
    window.ack_min_window_ms = 5000;
    Rig w(window);
    lose_the_server(w);
    read_status(w, 5, 1000);                       // four seconds
    CHECK(why_of_ack(w) == "still_active");
    w.node.step(1000);
    w.get("/api/status");
    CHECK(why_of_ack(w) == "cleared");

    Settings many = with_token();
    many.ack_min_heartbeats = 5;
    many.ack_min_window_ms = 0;
    Rig m(many);
    lose_the_server(m);
    read_status(m, 4, 100);
    CHECK(why_of_ack(m) == "still_active");
    m.get("/api/status");
    CHECK(why_of_ack(m) == "cleared");
}

int main() { return check::run_all("node"); }
