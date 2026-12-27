// Bench check: WRITES a new log file with made-up readings to a FAT32 card in J902.
// Heartbeat LED solid on = logging. Off = not logging (see `state` in the debugger).
// After 10 s, cut power, put the card in a PC and open the newest LOGxxxxx.CSV.
#include "hal_spi_card.hpp"
#include "pdb/sd_logger.hpp"
#include "stm32g4xx_hal.h"
#include "system.hpp"

volatile int state = -1;

int main() {
    pdb::target::HalGpio gpio;
    pdb::target::startBoard(gpio);
    static pdb::target::HalSpiCard spi(gpio);
    static pdb::SdLogger log(spi);
    pdb::Snapshot snapshot;
    for (std::size_t i = 0; i < pdb::kMonitors.size(); ++i) {
        snapshot.monitors[i] = {true, pdb::kMonitors[i].nominalMilliVolt, 1000};
    }
    while (true) {
        snapshot.uptimeMs = HAL_GetTick();
        log.update(HAL_GetTick(), snapshot);
        state = static_cast<int>(log.state());
        gpio.write(pdb::kHeartbeatN, log.state() != pdb::SdLogger::State::Logging);
    }
}
