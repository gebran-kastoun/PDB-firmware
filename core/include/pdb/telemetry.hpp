// The board's state at one moment. Drivers fill it in; protocol, SD and CAN send it out.
#pragma once
#include <array>
#include <cstdint>

#include "pdb/board.hpp"

namespace pdb {

struct MonitorReading {
    bool valid = false;  // false if the last I2C read failed
    std::int32_t milliVolt = 0;
    std::int32_t milliAmp = 0;
};

struct Snapshot {
    std::uint32_t uptimeMs = 0;
    std::array<MonitorReading, kMonitors.size()> monitors{};
    std::uint8_t channelOnMask = 0;    // bit 0 = CH1: what we commanded
    std::uint8_t channelGoodMask = 0;  // bit 0 = CH1: power good / no eFuse fault
    bool logicGood = false;            // 3V3 power good
    std::uint16_t warningMask = 0;     // bit n = kMonitors[n] went over its limit
};

}  // namespace pdb
