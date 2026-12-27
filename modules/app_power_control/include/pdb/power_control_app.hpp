// Switches channels from the host and reports power good. No current readings.
#pragma once
#include "pdb/channel_control.hpp"
#include "pdb/host_protocol.hpp"
#include "pdb/status_reader.hpp"

namespace pdb {

class PowerControlApp final : private IHostCommands {
public:
    PowerControlApp(IGpio& gpio, ISerial& serial)
        : channels_(gpio), status_(gpio), protocol_(serial, *this) {}
    void update(std::uint32_t nowMs) {
        if (nowMs - lastStatusMs_ >= 10) {
            lastStatusMs_ = nowMs;
            status_.update();
        }
        snapshot_.uptimeMs = nowMs;
        snapshot_.channelOnMask = channels_.onMask();
        snapshot_.channelGoodMask = status_.channelGoodMask();
        snapshot_.logicGood = status_.logicGood();
        protocol_.update(nowMs, snapshot_);
    }

private:
    Result setChannel(std::size_t channel, bool on, bool force) override {
        switch (channels_.set(channel, on, force)) {
            case ChannelControl::Result::Ok: return Result::Ok;
            case ChannelControl::Result::NeedsForce: return Result::NeedsForce;
            case ChannelControl::Result::BadChannel: break;
        }
        return Result::BadChannel;
    }
    Result clearWarnings() override { return Result::Unavailable; }

    ChannelControl channels_;
    StatusReader status_;
    HostProtocol protocol_;
    Snapshot snapshot_;
    std::uint32_t lastStatusMs_ = 0;
};

}  // namespace pdb
