#pragma once
#include "hal_gpio.hpp"

namespace pdb::target {

enum class ClockSource {
    Crystal,   // 170 MHz from the 20 MHz crystal
    Internal,  // 170 MHz from the internal RC; crystal failed. Less accurate.
    Failed,    // PLL would not start; still running at 16 MHz
};

// Call first in every app's main(). Puts the outputs in their safe state before
// starting the crystal, so a dead crystal can't delay it.
ClockSource startBoard(HalGpio& gpio);

}  // namespace pdb::target
