// Combined test: i2c + ina226 + uart + protocol.
// On J1003 at 115200, send "stream 200" and compare each rail with a multimeter.
#include "hal_i2c_bus.hpp"
#include "pdb/monitoring_app.hpp"
#include "system.hpp"
#include "uart.hpp"

int main() {
    pdb::target::HalGpio gpio;
    pdb::target::startBoard(gpio);
    pdb::target::uart().begin();
    static pdb::target::HalI2cBus bus;
    bus.begin();
    static pdb::MonitoringApp app(bus, pdb::target::uart());
    app.begin(HAL_GetTick());
    while (true) app.update(HAL_GetTick());
}
