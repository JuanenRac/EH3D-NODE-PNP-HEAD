// =============================================================================
// EH3D-NODE-PNP-HEAD - core/head_node.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-PNP-HEAD - core/head_node.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
// What the node says on the network. It speaks HTTP on one port, with the same words as the other nodes of the suite (the token as `Authorization: Bearer <token>`, never in the address):
//   GET  /api/status                       the head and all its nozzles as one line of JSON (always answered)
//   GET  /api/nozzle?n=N                   one nozzle (needs the token)
//   POST /api/nozzle/pick?n=N              opens the valve of the nozzle and answers when the vacuum says whether a part is held
//   POST /api/nozzle/place?n=N             releases the part (valve closed, a short puff) and answers when it is done; only at or below the release height
//   POST /api/nozzle/blow?n=N              a puff of air alone; refused while the nozzle holds a part
//   POST /api/z?n=N&mm=H                   moves the nozzle to the height H and answers when it is there
//   POST /api/rotate?n=N&deg=D             turns the nozzle to the angle D and answers when it is there; only at or above the turning height
//   POST /api/light?up=P&down=Q            the two lights, in percent (a word that is left out stays as it is)
//   POST /api/stop                         stops every move and switches the actuators off; the vacuum is not touched
//   POST /api/parked                       a person confirms that the nozzles are at the top and the rotations at zero; needed after every start when motors are driven
//   POST /api/ack[?n=N]                    clears the fault of a nozzle whose cause is gone, or (without n) the safe state of the head
//   POST /api/vacuum/calibrate?n=N&kind=zero|scale[&kpa=K]   sets the zero or the scale of a sensor from its reading; only if the settings allow it and the sensor is analog
//   POST /api/xy?moving=1|0                the machine asks to move in X and Y (granted only while every nozzle is raised to z_safe_mm) or says it stopped
//   GET/POST /api/actuator?id=I[&percent=P] one generic actuator (1 to 4): its state, or set it (0 or 100; 0 to 100 for a PWM one)
//   GET /api/dispenser, POST /api/dispenser/pulse|prime|stop   the paste dispenser profile, on the actuator that the settings name
//   POST /api/selftest                     the check of the head on itself (head_selftest.hpp): it opens each valve, so it runs only when it is asked for
// The words are built here so that the server, the desktop programs and the tests read the same ones. A node without a token refuses every request that moves or changes
// something. If the server is not heard for `link_lost_ms` the head goes to its safe state (see head.hpp),
// and leaves it only after a run of reads of the status with the token (`ack_min_heartbeats`, `ack_min_window_ms`).
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "auth.hpp"
#include "head.hpp"
#include "head_actuators.hpp"
#include "head_dispenser.hpp"
#include "head_selftest_report.hpp"
#include "head_sim.hpp"
#include "json.hpp"
#include "version.hpp"

namespace pnp_head {

struct Request {
    std::string method;
    std::string path;
    std::string query;
};

struct Response {
    int status = 200;
    std::string body;
};

/// Splits `POST /api/nozzle/pick?n=2 HTTP/1.1` (the first line of a request).
inline bool parse_request_line(const std::string& line, Request& out) {
    std::size_t a = line.find(' ');
    if (a == std::string::npos || a == 0) return false;
    std::size_t b = line.find(' ', a + 1);
    // the version of HTTP ends the line: without it the line was cut short, and `mm=35` may have arrived as `mm=3`
    if (b == std::string::npos || line.compare(b + 1, 5, "HTTP/") != 0) return false;
    std::string target = line.substr(a + 1, b - a - 1);
    if (target.empty() || target[0] != '/') return false;
    out.method = line.substr(0, a);
    std::size_t q = target.find('?');
    out.path = q == std::string::npos ? target : target.substr(0, q);
    out.query = q == std::string::npos ? "" : target.substr(q + 1);
    return true;
}

inline std::string query_value(const std::string& query, const std::string& key) {
    std::size_t pos = 0;
    while (pos <= query.size()) {
        std::size_t end = query.find('&', pos);
        if (end == std::string::npos) end = query.size();
        std::string pair = query.substr(pos, end - pos);
        std::size_t eq = pair.find('=');
        if (eq != std::string::npos && pair.substr(0, eq) == key) return pair.substr(eq + 1);
        pos = end + 1;
    }
    return "";
}

/// Whether the query names `key` at all, with a value or without: a field that is there and cannot be read is refused, never taken as left out.
inline bool query_has(const std::string& query, const std::string& key) {
    std::size_t pos = 0;
    while (pos <= query.size()) {
        std::size_t end = query.find('&', pos);
        if (end == std::string::npos) end = query.size();
        std::string pair = query.substr(pos, end - pos);
        if (pair.substr(0, pair.find('=')) == key) return true;
        pos = end + 1;
    }
    return false;
}

inline std::string error_body(const char* error, const char* key = nullptr) {
    eh3d::json::Writer w;
    w.begin_object().field("error", error);
    if (key) w.field("key", key);
    w.end_object();
    return w.str();
}

/// The brake on wrong tokens, kept for each source (the address a request came from; 0 when the transport does not say): after `free_tries` wrong tokens in a row from one source the
/// node refuses that source for a wait that doubles with every further wrong token (up to `max_wait_ms`); a right token puts it back. 0 free tries is no brake. Eight sources are
/// kept; when they are all busy the one used longest ago is forgotten, a refused one last. The clock is the node's own millisecond counter, and may wrap.
class SourceBrake {
public:
    struct Rules {
        std::uint32_t free_tries = 5;
        std::uint32_t first_wait_ms = 1000;
        std::uint32_t max_wait_ms = 300000;
    };
    SourceBrake() = default;
    explicit SourceBrake(const Rules& rules) : rules_(rules) {}

    /// True while this source is refused without its token being looked at.
    bool locked(std::uint32_t source, std::uint32_t now_ms) const {
        for (const Slot& s : slots_)
            if (s.used && s.source == source) return s.locked && static_cast<std::int32_t>(s.until_ms - now_ms) > 0;
        return false;
    }

    /// A wrong token from this source.
    void failed(std::uint32_t source, std::uint32_t now_ms) {
        if (rules_.free_tries == 0) return;
        Slot& s = slot_for(source);
        s.seq = ++clock_;
        if (s.failures < 0xFFFFFFFFu) ++s.failures;
        if (s.failures < rules_.free_tries) return;
        std::uint32_t wait = rules_.first_wait_ms == 0 ? 1 : rules_.first_wait_ms;
        const std::uint32_t max_wait = rules_.max_wait_ms < wait ? wait : rules_.max_wait_ms;
        for (std::uint32_t i = rules_.free_tries; i < s.failures && wait < max_wait; ++i) wait = wait > max_wait / 2 ? max_wait : wait * 2;
        s.until_ms = now_ms + wait;
        s.locked = true;
    }

    /// The right token from this source: its count starts again.
    void succeeded(std::uint32_t source) {
        for (Slot& s : slots_)
            if (s.used && s.source == source) s = Slot{};
    }

    std::uint32_t failures(std::uint32_t source) const {
        for (const Slot& s : slots_)
            if (s.used && s.source == source) return s.failures;
        return 0;
    }

private:
    struct Slot {
        bool used = false;
        bool locked = false;
        std::uint32_t source = 0;
        std::uint32_t failures = 0;
        std::uint32_t until_ms = 0;
        std::uint32_t seq = 0;
    };
    Slot& slot_for(std::uint32_t source) {
        Slot* free_slot = nullptr;
        Slot* oldest = nullptr;
        for (Slot& s : slots_) {
            if (s.used && s.source == source) return s;
            if (!s.used) { if (free_slot == nullptr) free_slot = &s; continue; }
            if (oldest == nullptr || (oldest->locked && !s.locked) || (oldest->locked == s.locked && s.seq < oldest->seq)) oldest = &s;
        }
        Slot& s = free_slot != nullptr ? *free_slot : *oldest;
        s = Slot{};
        s.used = true;
        s.source = source;
        return s;
    }
    Rules rules_;
    Slot slots_[8];
    std::uint32_t clock_ = 0;
};

class Node {
public:
    Node(const Settings& settings, Io& io)
        : head_(settings), acts_(settings), disp_(settings, acts_), io_(io),
          brake_(SourceBrake::Rules{static_cast<std::uint32_t>(settings.token_brake_tries), static_cast<std::uint32_t>(settings.token_brake_first_wait_ms),
                                    static_cast<std::uint32_t>(settings.token_brake_max_wait_ms)}) {}

    /// A second judge of the orders, given by whoever knows the hardware (core/head_machine.hpp): it says why an order cannot be carried out, or "" when it can. It is asked only for
    /// orders with the token that would move or change something.
    void set_gate(std::function<const char*(const Request&)> gate) { gate_ = std::move(gate); }
    /// The numbers of the nozzles whose height the wiring cannot answer for, separated by commas ("" when it can for all): the status never says that X and Y are clear then.
    void set_blind_nozzles(std::function<std::string()> blind) { blind_ = std::move(blind); }
    /// How many times an output did not follow what was written to it since the start (the firmware says it; a computer with no pins has none).
    void set_output_faults(unsigned long faults) { output_faults_ = faults; }

    Actuators& actuators() { return acts_; }
    const Actuators& actuators() const { return acts_; }
    Dispenser& dispenser() { return disp_; }
    const Dispenser& dispenser() const { return disp_; }
    Head& head() { return head_; }
    const Head& head() const { return head_; }

    void start() {
        started_ = io_.now_ms();
        head_.heard(started_);
        poll_stop();
    }

    /// Lets time pass in steps of 10 ms: the sensors are read and the head decides. The firmware calls this all the time; the commands call it while they wait.
    void step(std::uint32_t ms) {
        while (ms > 0) {
            std::uint32_t dt = ms > 10 ? 10 : ms;
            io_.wait(dt);
            poll_stop();  // before the tick: nothing moves on in a tick after the button was seen
            double raw[kMaxNozzles] = {0, 0, 0, 0, 0, 0};
            io_.read_raw(raw, head_.count());
            head_.tick(io_.now_ms(), dt, raw);
            if (head_.safe()) acts_.enter_safe(); else acts_.leave_safe();  // the generic actuators follow the safe state of the head
            acts_.tick(io_.now_ms());
            disp_.tick(io_.now_ms());  // after the actuators: a pump the safe state switched off ends the pulse
            // after the tick, never before: a silence that was already too long (a link that is gone, a task that did not run) is judged before anything new is heard
            if (waiting_) io_.listen();
            ms -= dt;
        }
    }

    /// Lets time pass while a command waits: the transport hears the server in the meantime (a stop gets through, and a wait does not hide a lost server).
    void wait(std::uint32_t ms) { wait_for(ms); }
    std::uint32_t now_ms() const { return io_.now_ms(); }
    /// How many stops were taken since the start: something long that waits can tell that one arrived.
    std::uint32_t stops() const { return stops_; }

    /// `source` is the address the request came from (as a number; 0 when the transport does not say): the brake on wrong tokens is kept for each source.
    Response handle(const std::string& request_line, const std::string& bearer, std::uint32_t source = 0) {
        Request r;
        if (!parse_request_line(request_line, r)) return {400, error_body("bad_request")};
        poll_stop();  // every order is judged with a fresh reading of the stop button
        const bool status = r.path == "/api/status";
        if (status && r.method != "GET") return {405, error_body("bad_method")};
        if (!status && !known(r)) return {404, error_body("not_found")};
        const Settings& cfg = head_.settings();
        const std::uint32_t now = io_.now_ms();
        const bool stop_order = r.path == "/api/stop" && r.method == "POST";
        // a source that sent too many wrong tokens is refused for a while, whatever token it sends now (the right one included: it must not tell a guess from the answer); the stop and the
        // status are still answered, because a stop only makes the node safer and the status is public
        const bool refused = !status && !(stop_order && cfg.open_stop) && brake_.locked(source, now);
        if (refused) return {429, error_body("too_many_attempts")};
        const bool locked = brake_.locked(source, now);
        const bool authorized = !locked && !cfg.token.empty() && eh3d::auth::same_text(cfg.token, bearer);   // only the header: a token in the address would stay in logs and proxies
        if (authorized) {
            head_.heard(now);
            if (status) head_.heartbeat(now);  // only the reads of the status show that the server is there: an acknowledgement is not proof of itself
            brake_.succeeded(source);
        } else if (!locked && !cfg.token.empty() && !bearer.empty()) {
            brake_.failed(source, now);   // a token was presented and it is wrong: that is a guess
        }
        if (status) return {200, status_json()};
        if (!authorized && stop_order && cfg.open_stop) {
            // a stop needs no token: it only makes the node safer, and it is always carried out. It does not count as hearing the server (that needs the token). Two of them closer than the gap of
            // the settings still stop; only the answer of the second says that they came too fast.
            const bool soon = cfg.open_stop_gap_ms > 0 && open_stop_seen_ && static_cast<std::uint32_t>(now - open_stop_at_) < static_cast<std::uint32_t>(cfg.open_stop_gap_ms);
            if (!soon) {
                open_stop_seen_ = true;
                open_stop_at_ = now;
            }
            ++stops_;
            disp_.stop();
            actuators_off(now);
            const Result stopped = head_.stop();
            if (soon) return {429, error_body("too_many_requests")};
            return finish(stopped, 0);
        }
        if (!authorized) return {401, error_body("unauthorized")};
        if (r.path == "/api/nozzle") {
            if (r.method != "GET") return {405, error_body("bad_method")};
            int n = 0;
            if (!nozzle_of(r, n)) return {400, error_body("bad_request", "n")};
            return {200, nozzle_json(n)};
        }
        if (r.path == "/api/actuator" && r.method == "GET") {
            int id = 0;
            if (!actuator_of(r, id)) return {400, error_body("bad_request", "id")};
            return {200, actuator_json(id)};
        }
        if (r.path == "/api/dispenser" && r.method == "GET") return {200, dispenser_json()};
        if (r.method != "POST") return {405, error_body("bad_method")};
        // while a command waits, the others are heard (they count for the link) but only a stop and letting go of the X and Y axes are carried out
        if (waiting_ && r.path != "/api/stop" && !(r.path == "/api/xy" && query_value(r.query, "moving") == "0")) return finish(Result{false, "busy"}, 0);
        if (gate_) {
            const char* why = gate_(r);
            if (why != nullptr && *why != '\0') return finish(Result{false, why}, 0);
        }
        if (r.path == "/api/stop") {
            ++stops_;
            disp_.stop();  // a dispenser that runs is stopped by a stop too (the vacuum is not)
            actuators_off(io_.now_ms());
            return finish(head_.stop(), 0);
        }
        if (r.path == "/api/actuator") {
            int id = 0;
            long long pct = 0;
            if (!actuator_of(r, id)) return {400, error_body("bad_request", "id")};
            if (!cfg::parse_int(query_value(r.query, "percent"), 0, 100, pct)) return {400, error_body("bad_request", "percent")};
            const ActuatorResult a = acts_.set(id, static_cast<int>(pct), io_.now_ms());
            return {act_status(a.why, a.ok), actuator_body(a.ok, a.why, id)};
        }
        if (r.path == "/api/dispenser/pulse" || r.path == "/api/dispenser/prime" || r.path == "/api/dispenser/stop") {
            DispenserResult d;
            if (r.path == "/api/dispenser/stop") disp_.stop();
            else d = r.path == "/api/dispenser/pulse" ? disp_.pulse(io_.now_ms()) : disp_.prime(io_.now_ms());
            return {act_status(d.why, d.ok), dispenser_body(d.ok, d.why)};
        }
        if (r.path == "/api/selftest") {
            const SelfTestReport rep = self_test(*this);
            // a check that ran to its end is a 200 also when something failed; one that did not start or was cut short is a 409
            return {rep.why == "ok" || rep.why == "failed" ? 200 : 409, selftest_json(rep)};
        }
        if (r.path == "/api/light") {
            long long up = -1, down = -1;
            std::string u = query_value(r.query, "up"), d = query_value(r.query, "down");
            if (query_has(r.query, "up") && !cfg::parse_int(u, 0, 100, up)) return {400, error_body("bad_request", "up")};
            if (query_has(r.query, "down") && !cfg::parse_int(d, 0, 100, down)) return {400, error_body("bad_request", "down")};
            return finish(head_.set_light(static_cast<int>(up), static_cast<int>(down)), 0);
        }
        if (r.path == "/api/xy") {
            const std::string m = query_value(r.query, "moving");
            if (m != "0" && m != "1") return {400, error_body("bad_request", "moving")};
            return finish(head_.xy_move(m == "1"), 0);
        }
        if (r.path == "/api/parked") return finish(head_.confirm_parked(), 0);
        if (r.path == "/api/ack" && !query_has(r.query, "n")) return finish(head_.ack(0, io_.now_ms()), 0);
        int n = 0;
        if (!nozzle_of(r, n)) return {400, error_body("bad_request", "n")};
        if (r.path == "/api/ack") return finish(head_.ack(n, io_.now_ms()), n);
        if (r.path == "/api/nozzle/pick") {
            Result res = head_.pick(n, io_.now_ms());
            if (!res.ok) return finish(res, n);
            // wait for the vacuum to say if a part is held
            const std::uint32_t limit = static_cast<std::uint32_t>(head_.settings().vacuum_settle_ms) + 200;
            for (std::uint32_t t = 0; t < limit && head_.nozzle(n).phase == Phase::Evacuating; t += 10) wait_for(10);
            const Nozzle& z = head_.nozzle(n);
            Result out;
            out.ok = z.phase == Phase::Holding;
            out.why = z.last_result;
            return finish(out, n);
        }
        if (r.path == "/api/nozzle/place" || r.path == "/api/nozzle/blow") {
            Result res = r.path == "/api/nozzle/place" ? head_.place(n, io_.now_ms()) : head_.blow(n, io_.now_ms());
            if (!res.ok) return finish(res, n);
            wait_for(static_cast<std::uint32_t>(head_.settings().blow_ms) + 20);
            // a place waits for the sensor to say that the vacuum is gone
            const std::uint32_t check = static_cast<std::uint32_t>(head_.settings().release_check_ms) + 20;
            for (std::uint32_t t = 0; t < check && head_.nozzle(n).phase == Phase::Releasing; t += 10) wait_for(10);
            // the safe state closes the puff short (unless safe_vacuum is hold): that is not a puff that was done
            if (head_.safe() && head_.settings().safe_vacuum == SafeVacuum::Off) return finish(Result{false, "safe_state"}, n);
            Result out;
            out.ok = head_.nozzle(n).phase == Phase::Idle;
            out.why = out.ok || head_.nozzle(n).phase == Phase::Fault ? head_.nozzle(n).last_result : "not_finished";
            return finish(out, n);
        }
        if (r.path == "/api/z") {
            double mm = 0;
            if (!cfg::parse_double(query_value(r.query, "mm"), -1000, 1000, mm)) return {400, error_body("bad_request", "mm")};
            Result res = head_.move_z(n, mm);
            if (!res.ok) return finish(res, n);
            const double travel = std::fabs(head_.nozzle(n).z_target - head_.nozzle(n).z);
            wait_for(static_cast<std::uint32_t>(travel / head_.settings().z_speed_mm_s * 1000.0) + 20);
            return finish(arrived(head_.nozzle(n).z, mm, n), n);
        }
        if (r.path == "/api/rotate") {
            double deg = 0;
            if (!cfg::parse_double(query_value(r.query, "deg"), -100000, 100000, deg)) return {400, error_body("bad_request", "deg")};
            Result res = head_.rotate(n, deg);
            if (!res.ok) return finish(res, n);
            const double travel = std::fabs(head_.nozzle(n).a_target - head_.nozzle(n).a);
            wait_for(static_cast<std::uint32_t>(travel / head_.settings().rot_speed_deg_s * 1000.0) + 20);
            return finish(arrived(head_.nozzle(n).a, deg, n), n);
        }
        if (r.path == "/api/vacuum/calibrate") {
            const std::string kind = query_value(r.query, "kind");
            if (kind != "zero" && kind != "scale") return {400, error_body("bad_request", "kind")};
            double kpa = 0;
            if (kind == "scale" && !cfg::parse_double(query_value(r.query, "kpa"), 1, 200, kpa)) return {400, error_body("bad_request", "kpa")};
            return finish(head_.calibrate(n, kind == "zero", kpa), n);
        }
        return {404, error_body("not_found")};
    }

    /// The codes behind the verdict of the node on itself.
    std::vector<std::string> selfcheck_codes() const {
        std::vector<std::string> codes;
        if (head_.settings().token.empty()) codes.push_back("HDN-S01");
        if (head_.safe()) codes.push_back("HDN-S02");
        if (head_.motor_fault()) codes.push_back("HDN-M01");
        bool faulty = false;
        for (int n = 1; n <= head_.count(); ++n) if (head_.nozzle(n).phase == Phase::Fault) faulty = true;
        if (faulty) codes.push_back("HDN-F01");
        bool short_of_vacuum = false;
        for (int n = 1; n <= head_.count(); ++n) if (head_.nozzle(n).alarm == Alarm::VacuumNotReached) short_of_vacuum = true;
        if (short_of_vacuum) codes.push_back("HDN-V01");
        if (head_.settings().calibration_enabled) codes.push_back("HDN-C01");
        return codes;
    }

    /// Every code the node's check can raise, for the page of the contract and its test.
    static std::vector<const char*> all_codes() { return {"HDN-S01", "HDN-S02", "HDN-M01", "HDN-F01", "HDN-V01", "HDN-C01"}; }

    static const char* severity(const std::string& code) {
        if (code == "HDN-S02" || code == "HDN-M01") return "fail";
        if (code == "HDN-C01" || code == "HDN-V01") return "info";
        return "warn";
    }

    std::string status_json() const {
        std::vector<std::string> codes = selfcheck_codes();
        const char* verdict = "ok";
        std::string joined;
        for (const std::string& c : codes) {
            if (!joined.empty()) joined += ",";
            joined += c;
            std::string sev = severity(c);
            if (sev == "fail") verdict = "fail";
            else if (sev == "warn" && std::string(verdict) != "fail") verdict = "warn";
        }
        eh3d::json::Writer w;
        w.begin_object();
        w.field("node", head_.settings().name).field("version", kVersion).field("nozzle_count", head_.count());
        w.field("safe", head_.safe()).field("safe_reason", head_.safe_reason()).field("safe_code", head_.stop_latched() ? "HEAD-E01" : head_.safe() ? "HEAD-L01" : "none");
        w.field("stop_input", stop_mode_text(head_.settings().stop_input)).field("stop_pin", head_.settings().stop_pin);
        w.field("stop_open", head_.stop_open()).field("stop_latched", head_.stop_latched());
        // the time of the watch over the server, from the settings the head runs with: whoever asks can tell how often it has to
        w.field("link_lost_ms", head_.settings().link_lost_ms);
        w.field("pump", head_.pump()).field("pump_run_s", static_cast<long long>(head_.pump_run_ms() / 1000u));
        w.field("light_up", head_.light_up()).field("light_down", head_.light_down());
        w.field("parked", head_.parked());
        w.field("motor_fault", head_.motor_fault());
        w.field("output_faults", static_cast<long long>(output_faults_));
        const std::string blind = blind_ ? blind_() : std::string();
        // the same answer as POST /api/xy?moving=1: a nozzle with no live height motor (or after a motor fault) is not known to be up
        w.field("xy_clear", blind.empty() && head_.xy_clear()).field("xy_moving", head_.xy_moving()).field("xy_blocking", blind.empty() ? head_.xy_blocking() : blind);
        w.key("z_safe_mm").number(head_.settings().z_safe_mm, 2);
        w.field("calibrated", head_.calibrated()).field("calibration_allowed", head_.settings().calibration_enabled);
        w.field("uptime_s", static_cast<long long>((io_.now_ms() - started_) / 1000u));
        w.field("selfcheck", verdict).field("selfcheck_codes", joined);
        w.key("nozzles").begin_array();
        for (int n = 1; n <= head_.count(); ++n) w.raw(nozzle_json(n));
        w.end_array();
        w.end_object();
        return w.str();
    }

    std::string nozzle_json(int n) const {
        const Nozzle& z = head_.nozzle(n);
        eh3d::json::Writer w;
        const bool digital = head_.settings().sensor[n - 1] == SensorKind::Digital;
        w.begin_object().field("n", n).field("phase", phase_text(z.phase)).field("fault", fault_code(z.fault));
        w.field("sensor", sensor_text(head_.settings().sensor[n - 1])).field("alarm", alarm_text(z.alarm)).field("alarm_code", alarm_code(z.alarm));
        w.field("valve", z.valve).field("blow", z.blow).field("part", z.phase == Phase::Holding).field("vacuum_ok", z.vac_ok).field("raised", head_.raised(n));
        w.key("kpa");
        if (digital) w.null(); else w.number(z.kpa, 1);
        w.key("z_mm").number(z.z, 2).key("z_target_mm").number(z.z_target, 2);
        w.key("a_deg").number(z.a, 1).key("a_target_deg").number(z.a_target, 1);
        w.field("last_result", z.last_result);
        w.field("picks", static_cast<long long>(z.picks)).field("failed_picks", static_cast<long long>(z.failed_picks));
        w.field("places", static_cast<long long>(z.places)).field("losses", static_cast<long long>(z.losses));
        w.end_object();
        return w.str();
    }

    /// One generic actuator as the network says it: the level the pin must have is what the firmware drives (no pin is driven here).
    std::string actuator_json(int id) const {
        eh3d::json::Writer w;
        w.begin_object().field("id", id).field("configured", acts_.configured(id)).field("pin", acts_.pin(id));
        w.field("mode", acts_.mode(id) == ActuatorMode::Pwm ? "pwm" : "onoff").field("percent", acts_.percent(id)).field("level", acts_.level(id));
        w.field("timed_out", acts_.timed_out(id)).end_object();
        return w.str();
    }

    std::string dispenser_json() const {
        static const char* phases[] = {"idle", "pulsing", "retracting", "priming"};
        eh3d::json::Writer w;
        w.begin_object().field("configured", disp_.configured()).field("phase", phases[static_cast<int>(disp_.phase())]);
        w.field("busy", disp_.busy()).field("pulses", static_cast<long long>(disp_.pulses())).end_object();
        return w.str();
    }

    static std::string selftest_json(const SelfTestReport& rep) {
        eh3d::json::Writer w;
        w.begin_object().field("ok", rep.ok).field("why", rep.why.c_str()).field("ran", rep.ran);
        w.field("lights_ok", rep.lights_ok).field("lights_code", rep.lights_code.c_str());
        w.key("checks").begin_array();
        for (const NozzleCheck& c : rep.nozzles) {
            eh3d::json::Writer one;
            one.begin_object().field("n", c.nozzle).field("ok", c.ok).field("code", c.code.c_str()).field("result", c.result.c_str()).end_object();
            w.raw(one.str());
        }
        w.end_array().end_object();
        return w.str();
    }

private:
    /// A stop from the network switches every generic actuator off too; none of them is held off, the server may start it again.
    void actuators_off(std::uint32_t now) {
        for (int id = 1; id <= kMaxActuators; ++id)
            if (acts_.configured(id)) acts_.set(id, 0, now);
    }

    /// Time passing inside a command: the same as step(), and the node goes on listening.
    void wait_for(std::uint32_t ms) {
        waiting_ = true;
        step(ms);
        waiting_ = false;
    }

    /// Reads the stop button, when the settings have one. With no pin to read the loop counts as open.
    void poll_stop() {
        const Settings& c = head_.settings();
        if (c.stop_input == StopMode::Off) return;
        const bool level_high = c.stop_pin < 0 || io_.read_stop_level(c.stop_pin);
        head_.stop_reading(level_high, io_.now_ms());
        if (head_.stop_latched()) {  // at once, not at the next tick
            acts_.enter_safe();
            disp_.stop();
        }
    }

    static bool known(const Request& r) {
        static const char* paths[] = {"/api/nozzle", "/api/nozzle/pick", "/api/nozzle/place", "/api/nozzle/blow", "/api/z", "/api/rotate", "/api/light", "/api/stop", "/api/ack",
                                      "/api/parked", "/api/vacuum/calibrate", "/api/xy", "/api/actuator", "/api/dispenser", "/api/dispenser/pulse", "/api/dispenser/prime", "/api/dispenser/stop", "/api/selftest"};
        for (const char* p : paths) if (r.path == p) return true;
        return false;
    }

    static bool actuator_of(const Request& r, int& id) {
        long long v = 0;
        if (!cfg::parse_int(query_value(r.query, "id"), 1, kMaxActuators, v)) return false;
        id = static_cast<int>(v);
        return true;
    }

    /// The status of an answer about an actuator or the dispenser: a word that does not fit is a 400, any other refusal a 409.
    static int act_status(const std::string& why, bool ok) {
        if (ok) return 200;
        return (why == "out_of_range" || why == "bad_argument" || why == "bad_actuator") ? 400 : 409;
    }

    std::string actuator_body(bool ok, const char* why, int id) const {
        eh3d::json::Writer w;
        w.begin_object().field("ok", ok).field("why", why).key("actuator").raw(actuator_json(id)).end_object();
        return w.str();
    }

    std::string dispenser_body(bool ok, const char* why) const {
        eh3d::json::Writer w;
        w.begin_object().field("ok", ok).field("why", why).key("dispenser").raw(dispenser_json()).end_object();
        return w.str();
    }

    bool nozzle_of(const Request& r, int& n) const {
        long long v = 0;
        if (!cfg::parse_int(query_value(r.query, "n"), 1, head_.count(), v)) return false;
        n = static_cast<int>(v);
        return true;
    }

    /// A move is done only when the axis is where it was asked to go: the safe state or a fault in the middle of it sends the axis elsewhere or stops it.
    Result arrived(double now_at, double wanted, int n) const {
        if (head_.motor_fault()) return Result{false, "motor_fault"};  // the computed height says nothing about a motor that stalled
        if (std::fabs(now_at - wanted) < 1e-6) return Result();
        if (head_.safe()) return Result{false, "safe_state"};
        return Result{false, head_.nozzle(n).phase == Phase::Fault ? "fault" : "not_finished"};
    }

    static int status_of(const Result& res) {
        if (res.ok) return 200;
        if (res.why == "bad_nozzle" || res.why == "out_of_range") return 400;
        return 409;
    }

    std::string result_body(const Result& res, int n) const {
        eh3d::json::Writer w;
        w.begin_object().field("ok", res.ok).field("why", res.why);
        if (n > 0) w.field("n", n).key("nozzle").raw(nozzle_json(n));
        w.end_object();
        return w.str();
    }

    Response finish(const Result& res, int n) const { return {status_of(res), result_body(res, n)}; }

    Head head_;
    Actuators acts_;
    Dispenser disp_;
    Io& io_;
    SourceBrake brake_;
    std::uint32_t stops_ = 0;
    std::uint32_t open_stop_at_ = 0;     // when the last stop with no token was taken
    bool open_stop_seen_ = false;
    std::uint32_t started_ = 0;
    bool waiting_ = false;
    std::function<const char*(const Request&)> gate_;
    unsigned long output_faults_ = 0;
    std::function<std::string()> blind_;
};

}  // namespace pnp_head

#include "head_selftest.hpp"
