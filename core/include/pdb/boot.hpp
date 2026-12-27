#pragma once
#include "pdb/gpio.hpp"

namespace pdb {

// First thing to run after reset. Drives every OFF line low (channel ON), which
// matches the hardware pull-downs, so an MCU reset never cuts power to the Pixhawk.
void applySafeBootState(IGpio& gpio);

}  // namespace pdb
