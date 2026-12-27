// Bench check: sends made-up readings (nominal voltage, 1 A) over DroneCAN.
// Connect J903 to a Pixhawk or a USB-CAN adapter running the DroneCAN GUI Tool:
// node 42 "org.cuair.pdb" should appear. DON'T FLY WITH THIS: the numbers are fake.
// Heartbeat LED solid on = CAN started. Off = the crystal or CAN setup failed.
#include "hal_can_port.hpp"
#include "system.hpp"

int main() {
    pdb::target::HalGpio gpio;
    pdb::target::startBoard(gpio);
    static pdb::target::HalCanPort port;
    gpio.write(pdb::kHeartbeatN, !port.begin());
    static pdb::DroneCanNode node(port, pdb::target::readUniqueId());
    pdb::Snapshot snapshot;
    for (std::size_t i = 0; i < pdb::kMonitors.size(); ++i) {
        snapshot.monitors[i] = {true, pdb::kMonitors[i].nominalMilliVolt, 1000};
    }
    while (true) {
        snapshot.uptimeMs = HAL_GetTick();
        node.update(HAL_GetTick(), snapshot);
    }
}
