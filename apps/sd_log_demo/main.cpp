// Bench check: WRITES a new log file with made-up readings to a FAT32 card in J902.
// Heartbeat LED solid on = logging. Off = not logging (see `state` in the debugger).
// `longestPauseMs` shows how long the card ever held up other work.
// After 10 s, cut power, put the card in a PC and open the newest LOGxxxxx.CSV.
#include "hal_spi_card.hpp"
#include "pdb/sd_logger.hpp"
#include "stm32g4xx_hal.h"
#include "system.hpp"

volatile int state = -1;
volatile std::uint32_t longestPauseMs = 0;  // should stay at a few ms, even with a slow card

namespace {

// Stands in for the rest of the firmware.
class OtherWork final : public pdb::IWhileWaiting {
public:
    void whileWaiting() override {
        const std::uint32_t now = HAL_GetTick();
        if (started && now - lastMs > longestPauseMs) longestPauseMs = now - lastMs;
        lastMs = now;
        started = true;
        snapshot.uptimeMs = now;
        if (log != nullptr) log->log(now, snapshot);
    }
    pdb::Snapshot snapshot;
    pdb::SdLogger* log = nullptr;

private:
    std::uint32_t lastMs = 0;
    bool started = false;
};

}  // namespace

int main() {
    pdb::target::HalGpio gpio;
    pdb::target::startBoard(gpio);
    static pdb::target::HalSpiCard spi(gpio);
    static OtherWork other;
    static pdb::SdLogger log(spi, other);
    other.log = &log;
    for (std::size_t i = 0; i < pdb::kMonitors.size(); ++i) {
        other.snapshot.monitors[i] = {true, pdb::kMonitors[i].nominalMilliVolt, 1000};
    }
    while (true) {
        other.whileWaiting();
        log.service(HAL_GetTick());
        state = static_cast<int>(log.state());
        gpio.write(pdb::kHeartbeatN, log.state() != pdb::SdLogger::State::Logging);
    }
}
