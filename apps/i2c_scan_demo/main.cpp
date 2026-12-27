// Bench check, no serial needed. Heartbeat LED after each scan:
//   blinking        = all 10 INA226s answered
//   solid on        = some are missing; look at `missing` in the debugger
//   off             = the bus is stuck or shorted
#include "hal_i2c_bus.hpp"
#include "system.hpp"

volatile std::uint32_t missing = 0;  // bit n = kMonitors[n] did not answer

int main() {
    pdb::target::HalGpio gpio;
    pdb::target::startBoard(gpio);
    pdb::target::HalI2cBus bus;
    bool lit = false;
    while (true) {
        if (bus.begin()) {
            std::uint32_t result = 0;
            for (std::size_t i = 0; i < pdb::kMonitors.size(); ++i) {
                if (!bus.probe(pdb::kMonitors[i].address)) result |= 1u << i;
            }
            missing = result;
            lit = result != 0 || !lit;
        } else {
            lit = false;
        }
        gpio.write(pdb::kHeartbeatN, !lit);
        HAL_Delay(500);
    }
}
