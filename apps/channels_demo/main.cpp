// Bench check: UNPLUG ALL LOADS FIRST, including the Pixhawk.
// After 5 s, each channel from CH1 to CH7 switches off for 2 s, one at a time.
// Watch the channel's power-good LED, or measure its test point (TP1004-TP1011).
// The heartbeat LED is on while a channel is off.
#include "pdb/channel_control.hpp"
#include "stm32g4xx_hal.h"
#include "system.hpp"

int main() {
    pdb::target::HalGpio gpio;
    pdb::target::startBoard(gpio);
    pdb::ChannelControl channels(gpio);
    while (true) {
        HAL_Delay(5000);
        for (std::size_t i = 0; i < pdb::kChannels.size(); ++i) {
            channels.set(i, false, true);
            gpio.write(pdb::kHeartbeatN, false);
            HAL_Delay(2000);
            channels.set(i, true);
            gpio.write(pdb::kHeartbeatN, true);
            HAL_Delay(1000);
        }
    }
}
