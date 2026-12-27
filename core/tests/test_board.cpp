#include <set>
#include <string>
#include <vector>

#include "pdb/board.hpp"
#include "pdb/limits.hpp"
#include "pdb/serial.hpp"
#include "pdb/telemetry.hpp"
#include "test.hpp"

using namespace pdb;

static int id(Pin p) { return static_cast<int>(p.port) * 16 + p.number; }

TEST(no_pin_is_used_twice) {
    std::vector<Pin> pins{kLogic3v3PowerGood, kHeartbeatN, kUartTx, kUartRx, kI2cSda,
                          kI2cScl, kCanRx, kCanTx, kSdCs, kSdSck, kSdMiso, kSdMosi, kSdCardDetect};
    for (const auto& c : kChannels) {
        pins.push_back(c.off);
        pins.push_back(c.status);
    }
    pins.insert(pins.end(), kAlertLines.begin(), kAlertLines.end());
    pins.insert(pins.end(), kReservedPins.begin(), kReservedPins.end());
    std::set<int> seen;
    for (Pin p : pins) {
        CHECK(p.number < 16);
        CHECK(seen.insert(id(p)).second);
    }
}

TEST(monitor_addresses_match_the_schematic_straps) {
    const std::uint8_t expected[] = {0x40, 0x41, 0x42, 0x43, 0x44, 0x49, 0x45, 0x46, 0x47, 0x48};
    std::set<int> seen;
    for (std::size_t i = 0; i < kMonitors.size(); ++i) {
        CHECK_EQ(kMonitors[i].address, expected[i]);
        CHECK(seen.insert(kMonitors[i].address).second);
    }
}

TEST(every_alert_line_belongs_to_a_monitor) {
    for (Pin line : kAlertLines) {
        int users = 0;
        for (const auto& m : kMonitors) users += (m.alert == line) ? 1 : 0;
        CHECK(users >= 1);
    }
    for (const auto& m : kMonitors) {
        bool known = false;
        for (Pin line : kAlertLines) known = known || (line == m.alert);
        CHECK(known);
    }
}

TEST(only_poe_reports_a_fault_line) {
    for (const auto& c : kChannels) {
        CHECK_EQ(c.statusKind == StatusKind::FaultN, std::string(c.name) == "CH7_POE");
    }
}

TEST(warning_limits_fit_the_ina226_range) {
    for (std::size_t i = 0; i < kMonitors.size(); ++i) {
        const auto microVolt = static_cast<std::int64_t>(kWarnMilliAmp[i]) * kMonitors[i].shuntMicroOhm / 1000;
        CHECK(kWarnMilliAmp[i] > 0);
        CHECK(microVolt < 81920);  // INA226 full scale
    }
}
