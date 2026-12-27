#include "fakes.hpp"
#include "pdb/host_protocol.hpp"
#include "test.hpp"

using namespace pdb;

namespace {
struct Commands final : IHostCommands {
    int calls = 0;
    std::size_t channel = 99;
    bool on = false, force = false, cleared = false;
    Result setResult = Result::Ok;
    Result setChannel(std::size_t c, bool o, bool f) override {
        ++calls;
        channel = c;
        on = o;
        force = f;
        return setResult;
    }
    Result clearWarnings() override {
        cleared = true;
        return Result::Ok;
    }
};

struct Rig {
    fake::Serial serial;
    Commands commands;
    HostProtocol protocol{serial, commands};
    Snapshot snapshot;
    // Returns the reply without its checksum, after checking the checksum is right.
    std::string send(const std::string& text, std::uint32_t now = 0) {
        serial.sent.clear();
        serial.incoming = text + "\n";
        protocol.update(now, snapshot);
        return body(serial.sent);
    }
    static std::string body(const std::string& line) {
        if (line.empty()) return "";
        const auto star = line.find('*');
        CHECK(line.front() == '$' && star != std::string::npos && line.size() == star + 5);
        if (star == std::string::npos) return line;
        int sum = 0;
        for (std::size_t i = 1; i < star; ++i) sum ^= line[i];
        CHECK_EQ(std::stoi(line.substr(star + 1, 2), nullptr, 16), sum);
        return line.substr(0, star);
    }
};
}  // namespace

TEST(channel_commands_reach_the_right_channel) {
    Rig r;
    CHECK(r.send("ch 3 off") == "$OK");
    CHECK_EQ(r.commands.channel, 2u);
    CHECK(!r.commands.on);
    CHECK(!r.commands.force);
    CHECK(r.send("CH 7 On\r") == "$OK");
    CHECK_EQ(r.commands.channel, 6u);
    CHECK(r.commands.on);
    CHECK(r.send("ch 1 off force") == "$OK");
    CHECK(r.commands.force);
}
TEST(refusals_are_passed_back) {
    Rig r;
    r.commands.setResult = IHostCommands::Result::NeedsForce;
    CHECK(r.send("ch 1 off") == "$ERR,needs-force");
    r.commands.setResult = IHostCommands::Result::Unavailable;
    CHECK(r.send("ch 3 off") == "$ERR,unavailable");
}
TEST(malformed_commands_never_switch_anything) {
    Rig r;
    for (const char* bad : {"ch", "ch 3", "ch 0 off", "ch 8 off", "ch -1 off", "ch 3 of", "ch 3 offf",
                            "ch 3 off now", "ch 3x off", "ch 4294967297 off", "ch3 off",
                            "ch 3 off force x", "a b c d e f g h", "xyz"}) {
        CHECK(r.send(bad).rfind("$ERR,", 0) == 0);
    }
    CHECK_EQ(r.commands.calls, 0);
}
TEST(overlong_line_is_dropped_whole) {
    Rig r;
    CHECK(r.send(std::string(60, ' ') + "ch 3 off") == "$ERR,too-long");
    CHECK_EQ(r.commands.calls, 0);
    CHECK(r.send("ch 3 off") == "$OK");
}
TEST(blank_lines_are_silent) {
    Rig r;
    CHECK(r.send("") == "");
    CHECK(r.send("   \r") == "");
}
TEST(telemetry_line_has_the_documented_format) {
    Rig r;
    r.snapshot.uptimeMs = 1234;
    r.snapshot.channelOnMask = 0x7B;
    r.snapshot.channelGoodMask = 0x0B;
    r.snapshot.logicGood = true;
    r.snapshot.warningMask = 0x0202;
    r.snapshot.monitors[0] = {true, 5201, -15};
    r.snapshot.monitors[9] = {true, 24010, 1500};
    CHECK(r.send("status") == "$T,1234,7B,0B,1,0202,5201,-15,,,,,,,,,,,,,,,,,24010,1500");
}
TEST(worst_case_telemetry_still_fits) {
    Rig r;
    r.snapshot.uptimeMs = 0xFFFFFFFFu;
    for (auto& m : r.snapshot.monitors) m = {true, 40960, -40960};
    CHECK(r.send("status").size() > 100);
}
TEST(streaming_starts_repeats_and_stops) {
    Rig r;
    CHECK(r.send("stream 200", 1000) == "$OK");
    r.serial.sent.clear();
    r.protocol.update(1199, r.snapshot);
    CHECK(r.serial.sent.empty());
    r.protocol.update(1200, r.snapshot);
    CHECK(r.serial.sent.rfind("$T,", 0) == 0);
    CHECK(r.send("stream 0", 1300) == "$OK");
    r.serial.sent.clear();
    r.protocol.update(9000, r.snapshot);
    CHECK(r.serial.sent.empty());
    CHECK(r.send("stream 10") == "$ERR,bad-interval");
}
TEST(id_names_and_clear) {
    Rig r;
    CHECK(r.send("id") == "$ID,PDB_2P1_PEKKA,proto=1");
    CHECK(r.send("names") ==
          "$NAMES,CH1_PIX1,CH2_PIX2,CH3_AUX,CH4_SERVO,CH5_TILT,CH5_TILT_R,CH6_AIRDROP,CH7_POE,LOGIC_3V3,VIN_24V");
    CHECK(r.send("clear") == "$OK");
    CHECK(r.commands.cleared);
}
