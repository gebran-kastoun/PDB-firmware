// Base app: safe outputs, clocks running, heartbeat LED solid ON when the
// 20 MHz crystal works and OFF when it doesn't. mod/leds adds real blinking.
#include "stm32g4xx_hal.h"
#include "system.hpp"

int main() {
    pdb::target::HalGpio gpio;
    const auto clock = pdb::target::startBoard(gpio);
    const bool crystalOk = clock == pdb::target::ClockSource::Crystal;
    gpio.write(pdb::kHeartbeatN, !crystalOk);  // active low
    while (true) {
        __WFI();
    }
}
