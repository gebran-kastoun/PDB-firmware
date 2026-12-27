// Combined test: i2c + ina226 + alerts + channels + uart + protocol.
// To see a warning safely, lower one limit in core/include/pdb/limits.hpp below your test
// load, send "stream 200" on J1003, and watch the warn field.
#include "hal_i2c_bus.hpp"
#include "pdb/protection_app.hpp"
#include "system.hpp"
#include "uart.hpp"

int main() {
    static pdb::target::HalGpio gpio;
    pdb::target::startBoard(gpio);
    pdb::target::uart().begin();
    static pdb::target::HalI2cBus bus;
    bus.begin();
    static pdb::ProtectionApp app(gpio, bus, pdb::target::uart());
    app.begin(HAL_GetTick());
    while (true) app.update(HAL_GetTick());
}
