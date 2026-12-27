// DroneCAN node: announces the board and publishes every monitor to the Pixhawk.
//
// Each INA226 is sent as a BatteryInfo message with its own battery_id. The 24 V input is
// battery_id 0, the rest are their kMonitors index + 1. See README.md for Pixhawk setup.
#pragma once
#include <array>
#include <cstdint>

#include "canard.h"
#include "pdb/telemetry.hpp"

namespace pdb {

struct CanFrame {
    std::uint32_t id = 0;  // 29-bit extended ID
    std::uint8_t length = 0;
    std::array<std::uint8_t, 8> data{};
};

class ICanPort {
public:
    virtual bool send(const CanFrame& frame) = 0;  // false = no room, try again later
    virtual bool receive(CanFrame& frame) = 0;     // false = nothing waiting

protected:
    ~ICanPort() = default;
};

class DroneCanNode {
public:
    static constexpr std::uint8_t kDefaultNodeId = 42;
    using UniqueId = std::array<std::uint8_t, 16>;

    DroneCanNode(ICanPort& port, const UniqueId& uniqueId, std::uint8_t nodeId = kDefaultNodeId);
    DroneCanNode(const DroneCanNode&) = delete;
    DroneCanNode& operator=(const DroneCanNode&) = delete;

    // Call every loop.
    void update(std::uint32_t nowMs, const Snapshot& snapshot);

    static constexpr std::uint8_t batteryId(std::size_t monitor) {
        return static_cast<std::uint8_t>(monitor == kVinMonitor ? 0 : monitor + 1);
    }

private:
    static constexpr std::size_t kVinMonitor = kMonitors.size() - 1;

    void publishStatus();
    void publishBattery(std::size_t monitor, const MonitorReading& reading, bool warning);
    void answerNodeInfo(const CanardRxTransfer& request);
    std::size_t encodeStatus(std::uint8_t* out) const;
    void flush(std::uint32_t nowMs);

    static bool shouldAccept(const CanardInstance* canard, std::uint64_t* signature,
                             std::uint16_t typeId, CanardTransferType type, std::uint8_t source);
    static void onTransfer(CanardInstance* canard, CanardRxTransfer* transfer);

    ICanPort& port_;
    UniqueId uniqueId_;
    CanardInstance canard_{};
    alignas(8) std::array<std::uint8_t, 4096> memory_{};
    std::uint32_t uptimeSec_ = 0;
    std::uint32_t lastStatusMs_ = 0;
    std::uint32_t lastBatteryMs_ = 0;
    std::uint32_t lastSentMs_ = 0;
    std::uint16_t warnings_ = 0;
    std::size_t nextMonitor_ = 0;
    std::uint8_t health_ = 0;
    std::uint8_t statusTransferId_ = 0;
    // Transfer IDs are per message type, not per battery.
    std::uint8_t batteryTransferId_ = 0;
    bool started_ = false;
};

}  // namespace pdb
