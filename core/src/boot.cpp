#include "pdb/boot.hpp"

namespace pdb {

void applySafeBootState(IGpio& gpio) {
    for (const Channel& channel : kChannels) {
        gpio.configureOutput(channel.off, false);
    }
    for (const Channel& channel : kChannels) {
        gpio.configureInput(channel.status);
    }
    gpio.configureInput(kLogic3v3PowerGood);
    for (Pin alert : kAlertLines) {
        gpio.configureInput(alert);
    }
    gpio.configureOutput(kHeartbeatN, true);  // LED off
}

}  // namespace pdb
