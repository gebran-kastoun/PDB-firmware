// Bench check: open J1003 at 115200 8N1 with a 3.3 V USB-TTL adapter.
// You should see "alive" once a second, and everything you type echoed back.
#include "stm32g4xx_hal.h"
#include "system.hpp"
#include "uart.hpp"

int main() {
    pdb::target::HalGpio gpio;
    pdb::target::startBoard(gpio);
    auto& uart = pdb::target::uart();
    uart.begin();
    std::uint32_t last = HAL_GetTick();
    while (true) {
        char c;
        while (uart.read(c)) uart.write(&c, 1);
        if (HAL_GetTick() - last >= 1000) {
            last += 1000;
            uart.write("alive\r\n", 7);
        }
    }
}
