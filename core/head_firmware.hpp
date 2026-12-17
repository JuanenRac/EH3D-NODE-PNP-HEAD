// =============================================================================
// EH3D-NODE-PNP-HEAD - core/head_firmware.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-PNP-HEAD - core/head_firmware.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
// The layer between the pins of the board and the rules of the node, written so that a computer can run it with simulated pins (evidence = simulator):
//   - the outputs with a read-back (PNPH-043): an output is written, read back, and one that does not follow is switched off and held as a fault until a person releases it;
//   - the line that tells the controller of the machine that the nozzles are lifted (PNPH-049): high only while every nozzle is raised and the head is not safe;
//   - the words of the network (PNPH-042): the raw bytes of one HTTP request become a request line and the token of the header, the answer of the node becomes the bytes to send,
//     and the settings kept in storage are read.
// Nothing here touches a pin: the board gives an OutputPort and the tests give a simulated one. No pump, valve or driver has been tried.
#pragma once

#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

#include "head_actuators.hpp"
#include "head_config.hpp"
#include "head_node.hpp"

namespace pnp_head {

// ----------------------------------------------------------------------------- the outputs with a read-back (PNPH-043)

/// The pins of the board: an output is written as a level from 0 to 100 and read back through the sensing line of its driver (a current sense or a feedback pin).
class OutputPort {
public:
    virtual ~OutputPort() = default;
    virtual void write(int pin, int level_pct) = 0;
    virtual int read_back(int pin) = 0;
};

struct OutputCheck {
    bool ok = false;
    const char* why = "";  // "" when ok; no_follow when the read-back differs, output_fault while the pin is held after one
    int pin = -1;
    int wanted = 0;
    int seen = 0;
};

class OutputBank {
public:
    /// `tolerance_pct` is how far the read-back may be from the level that was written.
    explicit OutputBank(OutputPort& port, int tolerance_pct = 10) : port_(port), tolerance_(tolerance_pct) {}

    /// Writes a level and reads it back. An output that does not follow is written to 0 at once and held as a fault: it accepts only 0 until `release` is called for its pin.
    OutputCheck drive(int pin, int level_pct) {
        OutputCheck r;
        r.pin = pin;
        r.wanted = level_pct;
        if (level_pct < 0 || level_pct > 100) { r.why = "out_of_range"; return r; }
        if (held(pin) && level_pct != 0) { port_.write(pin, 0); r.why = "output_fault"; return r; }
        port_.write(pin, level_pct);
        r.seen = port_.read_back(pin);
        const int off = r.seen > level_pct ? r.seen - level_pct : level_pct - r.seen;
        if (off > tolerance_) {
            port_.write(pin, 0);
            if (!held(pin)) faulty_.push_back(pin);
            ++faults_;
            r.why = "no_follow";
            return r;
        }
        r.ok = true;
        return r;
    }

    /// Writes the level every configured actuator must have; returns how many did not follow (or are held).
    int apply(const Actuators& acts) {
        int bad = 0;
        for (int n = 1; n <= kMaxActuators; ++n) {
            if (!acts.configured(n)) continue;
            if (!drive(acts.pin(n), acts.level(n)).ok) ++bad;
        }
        return bad;
    }

    bool held(int pin) const {
        for (int p : faulty_) if (p == pin) return true;
        return false;
    }
    /// A person says the cause is gone: the pin may be driven again (and is judged again by the next read-back).
    void release(int pin) {
        for (std::size_t i = 0; i < faulty_.size(); ++i) if (faulty_[i] == pin) { faulty_.erase(faulty_.begin() + static_cast<std::ptrdiff_t>(i)); return; }
    }
    unsigned long faults() const { return faults_; }

private:
    OutputPort& port_;
    int tolerance_;
    std::vector<int> faulty_;
    unsigned long faults_ = 0;
};

// ----------------------------------------------------------------------------- the line "nozzles lifted" (PNPH-049)

/// The level the pin of the line must have: active (high, or low when `active_high` is false) only while every nozzle is raised and the head is not safe. A head that cannot say it
/// (safe, or a nozzle down) gives the inactive level, so a controller that reads a cut wire or a dead node never sees "clear" by mistake.
inline bool xy_clear_pin_level(const Head& head, bool active_high = true) {
    const bool clear = head.xy_clear() && !head.safe();
    return active_high ? clear : !clear;
}

// ----------------------------------------------------------------------------- the words of the network (PNPH-042)

constexpr std::size_t kMaxRequestBytes = 2048;

inline const char* status_text(int status) {
    switch (status) {
        case 200: return "OK";
        case 400: return "Bad Request";
        case 401: return "Unauthorized";
        case 404: return "Not Found";
        case 405: return "Method Not Allowed";
        case 409: return "Conflict";
        case 413: return "Payload Too Large";
        default: return "Error";
    }
}

/// The bytes that go back for an answer of the node: the token is never in them.
inline std::string http_bytes(const Response& r) {
    return "HTTP/1.1 " + std::to_string(r.status) + " " + status_text(r.status) + "\r\nContent-Type: application/json\r\nContent-Length: " + std::to_string(r.body.size()) +
           "\r\nConnection: close\r\n\r\n" + r.body;
}

inline std::string lower_text(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

/// Reads the bytes of one request (the request line and the headers, ending in an empty line) and gives them to the node. A request that is too long, that is not whole or that has
/// a body is refused with its own status; the token is read only from `Authorization: Bearer`. Returns the bytes to send back.
inline std::string serve_http(Node& node, const std::string& raw) {
    if (raw.size() > kMaxRequestBytes) return http_bytes({413, error_body("too_large")});
    const std::size_t head_end = raw.find("\r\n\r\n");
    if (head_end == std::string::npos) return http_bytes({400, error_body("bad_request")});
    if (head_end + 4 != raw.size()) return http_bytes({400, error_body("bad_request", "body")});  // the node has no request with a body
    const std::size_t first_end = raw.find("\r\n");
    const std::string line = raw.substr(0, first_end);
    std::string bearer;
    std::size_t pos = first_end + 2;
    while (pos < head_end + 2) {
        std::size_t end = raw.find("\r\n", pos);
        if (end == std::string::npos) end = head_end + 2;
        const std::string header = raw.substr(pos, end - pos);
        const std::size_t colon = header.find(':');
        if (colon != std::string::npos && lower_text(header.substr(0, colon)) == "authorization") {
            std::string value = header.substr(colon + 1);
            const std::size_t start = value.find_first_not_of(' ');
            value = start == std::string::npos ? "" : value.substr(start);
            if (value.size() > 7 && lower_text(value.substr(0, 7)) == "bearer ") bearer = value.substr(7);
        }
        pos = end + 2;
    }
    return http_bytes(node.handle(line, bearer));
}

/// The settings kept in storage: a text that cannot be read at all gives the defaults and says so; a text with problems keeps what was good (the token is never in the text).
struct LoadedSettings {
    Settings settings;
    bool from_defaults = false;
    std::vector<Problem> problems;
};

inline LoadedSettings load_settings(const std::string& stored) {
    LoadedSettings out;
    if (stored.empty() || stored.size() > 8192) { out.from_defaults = true; return out; }
    out.problems = parse_settings(stored, out.settings);
    return out;
}

}  // namespace pnp_head
