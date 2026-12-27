// Bench check: only READS the card, never writes. Heartbeat LED:
//   solid on   = card works and has a valid boot record
//   slow blink = card works but isn't formatted
//   off        = no card, or it failed (see `result` in the debugger)
#include "hal_spi_card.hpp"
#include "stm32g4xx_hal.h"
#include "system.hpp"

volatile int result = -1;

int main() {
    pdb::target::HalGpio gpio;
    pdb::target::startBoard(gpio);
    pdb::target::HalSpiCard spi(gpio);
    pdb::SdCard card(spi);
    static std::uint8_t block[pdb::SdCard::kBlockSize];
    bool lit = false;
    while (true) {
        auto status = card.begin();
        if (status == pdb::SdCard::Status::Ok) status = card.readBlock(0, block);
        result = static_cast<int>(status);
        const bool formatted = block[510] == 0x55 && block[511] == 0xAA;
        lit = status == pdb::SdCard::Status::Ok && (formatted || !lit);
        gpio.write(pdb::kHeartbeatN, !lit);
        HAL_Delay(500);
    }
}
