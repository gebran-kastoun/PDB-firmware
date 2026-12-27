// Combined test: channels + status + uart + protocol.
// On J1003 at 115200, try "ch 4 off", then "status". Unplug loads first.
#include "pdb/power_control_app.hpp"
#include "stm32g4xx_hal.h"
#include "system.hpp"
#include "uart.hpp"

int main() {
    static pdb::target::HalGpio gpio;
    pdb::target::startBoard(gpio);
    pdb::target::uart().begin();
    static pdb::PowerControlApp app(gpio, pdb::target::uart());
    while (true) app.update(HAL_GetTick());
}
