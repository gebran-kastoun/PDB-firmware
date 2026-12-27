// Overcurrent warnings from the INA226 alert lines. Warn only: nothing here switches a
// channel by itself, only a host command does.
#pragma once
#include "pdb/alert_watcher.hpp"
#include "pdb/channel_control.hpp"
#include "pdb/host_protocol.hpp"
#include "pdb/ina226.hpp"

namespace pdb {

class ProtectionApp final : private IHostCommands, private IAlertSource {
public:
    ProtectionApp(IGpio& gpio, II2cBus& bus, ISerial& serial)
        : bank_(bus), alerts_(gpio, *this), channels_(gpio), protocol_(serial, *this) {}
    void begin(std::uint32_t nowMs) {
        bank_.begin();
        lastReadMs_ = lastAlertMs_ = nowMs;
    }
    void update(std::uint32_t nowMs) {
        if (nowMs - lastAlertMs_ >= 10) {
            lastAlertMs_ = nowMs;
            alerts_.update();
        }
        if (nowMs - lastReadMs_ >= (bank_.readyMask() == 0 ? 1000u : 50u)) {
            lastReadMs_ = nowMs;
            bank_.readAll(snapshot_);
        }
        snapshot_.uptimeMs = nowMs;
        snapshot_.channelOnMask = channels_.onMask();
        snapshot_.warningMask = alerts_.warnings();
        protocol_.update(nowMs, snapshot_);
    }

private:
    bool readAlert(std::size_t monitor, bool& over) override { return bank_.readAlert(monitor, over); }
    Result setChannel(std::size_t channel, bool on, bool force) override {
        switch (channels_.set(channel, on, force)) {
            case ChannelControl::Result::Ok: return Result::Ok;
            case ChannelControl::Result::NeedsForce: return Result::NeedsForce;
            case ChannelControl::Result::BadChannel: break;
        }
        return Result::BadChannel;
    }
    Result clearWarnings() override {
        alerts_.clear();
        return Result::Ok;
    }

    MonitorBank bank_;
    AlertWatcher alerts_;
    ChannelControl channels_;
    HostProtocol protocol_;
    Snapshot snapshot_;
    std::uint32_t lastReadMs_ = 0;
    std::uint32_t lastAlertMs_ = 0;
};

}  // namespace pdb
