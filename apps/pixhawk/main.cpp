// Combined test: i2c + ina226 + can. Real readings on the Pixhawk; see modules/can/README.md.
#include "hal_can_port.hpp"
#include "hal_i2c_bus.hpp"
#include "pdb/pixhawk_app.hpp"
#include "system.hpp"

int main() {
    static pdb::target::HalGpio gpio;
    pdb::target::startBoard(gpio);
    static pdb::target::HalI2cBus bus;
    bus.begin();
    static pdb::target::HalCanPort can;
    can.begin();
    static pdb::PixhawkApp app(bus, can, pdb::target::readUniqueId());
    app.begin(HAL_GetTick());
    while (true) app.update(HAL_GetTick());
}
