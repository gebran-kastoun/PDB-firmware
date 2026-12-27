// Real monitor readings to the Pixhawk over DroneCAN, nothing else.
#pragma once
#include "pdb/drone_can_node.hpp"
#include "pdb/ina226.hpp"

namespace pdb {

class PixhawkApp {
public:
    PixhawkApp(II2cBus& bus, ICanPort& can, const DroneCanNode::UniqueId& id) : bank_(bus), node_(can, id) {}
    void begin(std::uint32_t nowMs) {
        bank_.begin();
        lastReadMs_ = nowMs;
    }
    void update(std::uint32_t nowMs) {
        if (nowMs - lastReadMs_ >= (bank_.readyMask() == 0 ? 1000u : 50u)) {
            lastReadMs_ = nowMs;
            bank_.readAll(snapshot_);
        }
        snapshot_.uptimeMs = nowMs;
        node_.update(nowMs, snapshot_);
    }

private:
    MonitorBank bank_;
    DroneCanNode node_;
    Snapshot snapshot_;
    std::uint32_t lastReadMs_ = 0;
};

}  // namespace pdb
