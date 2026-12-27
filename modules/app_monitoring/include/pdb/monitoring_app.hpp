// Reads all 10 monitors and reports them over UART. Can't switch channels.
#pragma once
#include "pdb/host_protocol.hpp"
#include "pdb/ina226.hpp"

namespace pdb {

class MonitoringApp final : private IHostCommands {
public:
    MonitoringApp(II2cBus& bus, ISerial& serial) : bank_(bus), protocol_(serial, *this) {
        snapshot_.channelOnMask = 0x7F;
    }
    void begin(std::uint32_t nowMs) {
        bank_.begin();
        lastReadMs_ = nowMs;
    }
    void update(std::uint32_t nowMs) {
        snapshot_.uptimeMs = nowMs;
        // If nothing answers, retry slowly so bus timeouts don't stall everything else.
        if (nowMs - lastReadMs_ >= (bank_.readyMask() == 0 ? 1000u : 50u)) {
            lastReadMs_ = nowMs;
            bank_.readAll(snapshot_);
        }
        protocol_.update(nowMs, snapshot_);
    }
    const Snapshot& snapshot() const { return snapshot_; }

private:
    Result setChannel(std::size_t, bool, bool) override { return Result::Unavailable; }
    Result clearWarnings() override { return Result::Unavailable; }

    MonitorBank bank_;
    HostProtocol protocol_;
    Snapshot snapshot_;
    std::uint32_t lastReadMs_ = 0;
};

}  // namespace pdb
