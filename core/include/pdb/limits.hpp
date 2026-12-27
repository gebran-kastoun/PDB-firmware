// Overcurrent WARNING limits. Firmware only reports; it never switches a channel off.
//
// PLACEHOLDERS: not from load data or thermal testing. Replace before trusting warnings.
#pragma once
#include <array>
#include <cstdint>

#include "pdb/board.hpp"

namespace pdb {

inline constexpr std::array<std::int32_t, kMonitors.size()> kWarnMilliAmp{{
    5000,   // CH1_PIX1
    5000,   // CH2_PIX2
    10000,  // CH3_AUX
    15000,  // CH4_SERVO
    10000,  // CH5_TILT
    10000,  // CH5_TILT_R
    5000,   // CH6_AIRDROP
    700,    // CH7_POE
    1500,   // LOGIC_3V3
    20000,  // VIN_24V
}};

}  // namespace pdb
