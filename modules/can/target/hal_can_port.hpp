// FDCAN1 in classic CAN mode on PA11 (RX) / PA12 (TX), 1 Mbit/s, connector J903.
#pragma once
#include "pdb/drone_can_node.hpp"
#include "stm32g4xx_hal.h"

namespace pdb::target {

class HalCanPort final : public ICanPort {
public:
    // Needs the 20 MHz crystal: CAN timing is too tight for the internal clock.
    bool begin();
    bool send(const CanFrame& frame) override;
    bool receive(CanFrame& frame) override;

private:
    void recoverFromBusOff();
    FDCAN_HandleTypeDef handle_{};
    bool running_ = false;
};

DroneCanNode::UniqueId readUniqueId();  // from the chip's factory serial number

}  // namespace pdb::target
