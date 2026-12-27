// Bench check: D1019 cycles normal -> warning -> fault, 5 s each.
// If it blinks at half or double speed, the clock setup is wrong.
// If it starts with the fault pattern and stays there, the crystal did not start.
#include "pdb/heartbeat.hpp"
#include "stm32g4xx_hal.h"
#include "system.hpp"

int main() {
    pdb::target::HalGpio gpio;
    const bool crystalOk = pdb::target::startBoard(gpio) == pdb::target::ClockSource::Crystal;
    pdb::Heartbeat led(gpio);
    while (true) {
        const auto step = (HAL_GetTick() / 5000u) % 3u;
        led.setMode(crystalOk ? static_cast<pdb::Heartbeat::Mode>(step) : pdb::Heartbeat::Mode::Fault);
        led.update(HAL_GetTick());
    }
}
