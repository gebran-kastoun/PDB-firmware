// STM32 I2C TIMINGR value and the bus timing it gives.
#pragma once
#include <cstdint>

namespace pdb {

struct I2cTiming {
    std::uint32_t reg;
    std::uint32_t kernelHz;

    // Time for a number of timing ticks, multiplied before dividing to stay exact.
    constexpr std::uint32_t ticksToNs(std::uint32_t ticks) const {
        return static_cast<std::uint32_t>(1000000000ull * ticks * ((reg >> 28) + 1) / kernelHz);
    }
    constexpr std::uint32_t sclLowNs() const { return ticksToNs((reg & 0xFF) + 1); }
    constexpr std::uint32_t sclHighNs() const { return ticksToNs(((reg >> 8) & 0xFF) + 1); }
    constexpr std::uint32_t dataSetupNs() const { return ticksToNs(((reg >> 20) & 0xF) + 1); }
};

// 100 kHz from the 16 MHz internal clock. Not 400 kHz on purpose: with 4.7k pull-ups and
// 10 monitors plus the J904 cable, SDA/SCL rise too slowly for the 300 ns fast-mode limit.
inline constexpr I2cTiming kI2c100kHz{0x30420F13u, 16000000u};

}  // namespace pdb
