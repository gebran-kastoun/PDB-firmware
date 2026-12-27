// Bench check: the heartbeat LED is on when CH1-CH7 and 3V3 all report good.
// Otherwise it flashes the number of the first bad channel (8 = 3V3), then pauses.
#include "pdb/status_reader.hpp"
#include "stm32g4xx_hal.h"
#include "system.hpp"

int main() {
    pdb::target::HalGpio gpio;
    pdb::target::startBoard(gpio);
    pdb::StatusReader status(gpio);
    while (true) {
        for (int i = 0; i < pdb::StatusReader::kSamples; ++i) {
            status.update();
            HAL_Delay(10);
        }
        int firstBad = status.logicGood() ? 0 : 8;
        for (int i = 6; i >= 0; --i) {
            if ((status.channelGoodMask() & (1 << i)) == 0) firstBad = i + 1;
        }
        if (firstBad == 0) {
            gpio.write(pdb::kHeartbeatN, false);
            continue;
        }
        for (int i = 0; i < firstBad; ++i) {
            gpio.write(pdb::kHeartbeatN, false);
            HAL_Delay(150);
            gpio.write(pdb::kHeartbeatN, true);
            HAL_Delay(250);
        }
        HAL_Delay(1000);
    }
}
