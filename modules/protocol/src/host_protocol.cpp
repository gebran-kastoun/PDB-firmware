#include "pdb/host_protocol.hpp"

#include "pdb/text_builder.hpp"

namespace pdb {
namespace {

constexpr int kMaxWords = 5;

bool same(const char* a, const char* b) {
    while (*a != '\0' && *a == *b) {
        ++a;
        ++b;
    }
    return *a == *b;
}

bool parseNumber(const char* text, std::uint32_t& out) {
    if (*text == '\0') return false;
    std::uint32_t value = 0;
    for (; *text != '\0'; ++text) {
        if (*text < '0' || *text > '9' || value > 99999999u) return false;
        value = value * 10 + static_cast<std::uint32_t>(*text - '0');
    }
    out = value;
    return true;
}

}  // namespace

// Adds "*XX\r\n", where XX is the XOR of everything between $ and *, like GPS NMEA.
template <typename Line>
void HostProtocol::finish(Line& line) {
    std::uint8_t sum = 0;
    for (std::size_t i = 1; i < line.size(); ++i) {
        sum = static_cast<std::uint8_t>(sum ^ static_cast<std::uint8_t>(line.data()[i]));
    }
    line.add('*').addHex(sum, 2).add("\r\n");
    if (!line.overflowed()) serial_.write(line.data(), line.size());
}

void HostProtocol::sendOk() {
    TextBuilder<16> line;
    line.add("$OK");
    finish(line);
}

void HostProtocol::sendError(const char* code) {
    TextBuilder<48> line;
    line.add("$ERR,").add(code);
    finish(line);
}

void HostProtocol::reply(IHostCommands::Result result) {
    switch (result) {
        case IHostCommands::Result::Ok: return sendOk();
        case IHostCommands::Result::BadChannel: return sendError("bad-channel");
        case IHostCommands::Result::NeedsForce: return sendError("needs-force");
        case IHostCommands::Result::Unavailable: break;
    }
    sendError("unavailable");
}

void HostProtocol::sendTelemetry(const Snapshot& s) {
    TextBuilder<256> line;
    line.add("$T,").addInt(s.uptimeMs);
    line.add(',').addHex(s.channelOnMask, 2).add(',').addHex(s.channelGoodMask, 2);
    line.add(',').add(s.logicGood ? '1' : '0').add(',').addHex(s.warningMask, 4);
    for (const MonitorReading& m : s.monitors) {
        if (m.valid) {
            line.add(',').addInt(m.milliVolt).add(',').addInt(m.milliAmp);
        } else {
            line.add(",,");
        }
    }
    finish(line);
}

void HostProtocol::handleLine(const Snapshot& snapshot) {
    const char* words[kMaxWords + 1] = {};
    int count = 0;
    bool inWord = false;
    for (std::size_t i = 0; i < length_; ++i) {
        if (line_[i] == ' ' || line_[i] == '\t') {
            line_[i] = '\0';
            inWord = false;
        } else if (!inWord) {
            if (count > kMaxWords) return sendError("bad-command");
            words[count++] = &line_[i];
            inWord = true;
        }
    }
    line_[length_] = '\0';
    if (count == 0) return;  // blank line

    if (count == 1 && same(words[0], "id")) {
        TextBuilder<64> line;
        line.add("$ID,PDB_2P1_PEKKA,proto=1");
        return finish(line);
    }
    if (count == 1 && same(words[0], "names")) {
        TextBuilder<192> line;
        line.add("$NAMES");
        for (const Monitor& m : kMonitors) line.add(',').add(m.name);
        return finish(line);
    }
    if (count == 1 && same(words[0], "status")) return sendTelemetry(snapshot);
    if (count == 1 && same(words[0], "clear")) return reply(commands_.clearWarnings());
    if (count == 2 && same(words[0], "stream")) {
        std::uint32_t ms = 0;
        if (!parseNumber(words[1], ms) || (ms != 0 && (ms < kMinStreamMs || ms > kMaxStreamMs))) {
            return sendError("bad-interval");
        }
        streamMs_ = ms;
        lastSentMs_ = nowMs_;
        return sendOk();
    }
    if ((count == 3 || count == 4) && same(words[0], "ch")) {
        std::uint32_t number = 0;
        if (!parseNumber(words[1], number) || number < 1 || number > kChannels.size()) {
            return sendError("bad-channel");
        }
        const bool on = same(words[2], "on");
        if (!on && !same(words[2], "off")) return sendError("bad-command");
        if (count == 4 && !same(words[3], "force")) return sendError("bad-command");
        return reply(commands_.setChannel(number - 1, on, count == 4));
    }
    sendError("bad-command");
}

void HostProtocol::update(std::uint32_t nowMs, const Snapshot& snapshot) {
    nowMs_ = nowMs;
    char c = 0;
    while (serial_.read(c)) {
        if (c == '\r' || c == '\n') {
            if (tooLong_) {
                sendError("too-long");
            } else {
                handleLine(snapshot);
            }
            length_ = 0;
            tooLong_ = false;
        } else if (length_ < kMaxCommand) {
            line_[length_++] = (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
        } else {
            tooLong_ = true;  // ignore the whole line, never run part of it
        }
    }
    if (streamMs_ != 0 && nowMs - lastSentMs_ >= streamMs_) {
        lastSentMs_ = nowMs;
        sendTelemetry(snapshot);
    }
}

}  // namespace pdb
