// The complete firmware. This is the one to flash for normal use.
#include "hal_can_port.hpp"
#include "hal_i2c_bus.hpp"
#include "pdb/pdb_app.hpp"
#include "system.hpp"
#include "uart.hpp"

int main() {
    static pdb::target::HalGpio gpio;
    pdb::target::startBoard(gpio);
    pdb::target::uart().begin();
    static pdb::target::HalI2cBus bus;
    bus.begin();
    static pdb::target::HalCanPort can;
    can.begin();
    static pdb::PdbApp app(gpio, bus, pdb::target::uart(), can, pdb::target::readUniqueId());
    app.begin(HAL_GetTick());
    while (true) app.update(HAL_GetTick());
}
