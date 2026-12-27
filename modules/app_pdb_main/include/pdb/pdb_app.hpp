// The complete firmware: monitoring, control, warnings, testing UI, Pixhawk and SD logging.
// Warn only: nothing here switches a channel by itself, only a host command does.
#pragma once
#include "pdb/alert_watcher.hpp"
#include "pdb/channel_control.hpp"
#include "pdb/drone_can_node.hpp"
#include "pdb/heartbeat.hpp"
#include "pdb/host_protocol.hpp"
#include "pdb/ina226.hpp"
#include "pdb/sd_logger.hpp"
#include "pdb/status_reader.hpp"

namespace pdb {

class PdbApp final : private IHostCommands, private IAlertSource, private IWhileWaiting {
public:
    PdbApp(IGpio& gpio, II2cBus& bus, ISerial& serial, ICanPort& can,
           const DroneCanNode::UniqueId& id, ISpiCard& sdCard)
        : bank_(bus), alerts_(gpio, *this), channels_(gpio), status_(gpio), heartbeat_(gpio),
          protocol_(serial, *this), pixhawk_(can, id), sdCard_(sdCard),
          logger_(sdCard, *this) {}

    void begin(std::uint32_t nowMs) {
        bank_.begin();
        lastFastMs_ = lastReadMs_ = nowMs;
    }

    void update(std::uint32_t nowMs) {
        runEverythingButCard(nowMs);
        logger_.service(nowMs);
    }

private:
    // The card is busy: keep the rest going until it's ready.
    void whileWaiting() override { runEverythingButCard(sdCard_.nowMs()); }

    void runEverythingButCard(std::uint32_t nowMs) {
        if (nowMs - lastFastMs_ >= 10) {
            lastFastMs_ = nowMs;
            status_.update();
            alerts_.update();
        }
        // If nothing answers, retry slowly so bus timeouts don't stall everything else.
        if (nowMs - lastReadMs_ >= (bank_.readyMask() == 0 ? 1000u : 50u)) {
            lastReadMs_ = nowMs;
            bank_.readAll(snapshot_);
        }
        snapshot_.uptimeMs = nowMs;
        snapshot_.channelOnMask = channels_.onMask();
        snapshot_.channelGoodMask = status_.channelGoodMask();
        snapshot_.logicGood = status_.logicGood();
        snapshot_.warningMask = alerts_.warnings();
        protocol_.update(nowMs, snapshot_);
        pixhawk_.update(nowMs, snapshot_);
        logger_.log(nowMs, snapshot_);
        heartbeat_.setMode(mode());
        heartbeat_.update(nowMs);
    }

    Heartbeat::Mode mode() const {
        const bool channelBad = (channels_.onMask() & ~status_.channelGoodMask()) != 0;
        if (bank_.readyMask() != 0x3FF || channelBad || !status_.logicGood()) return Heartbeat::Mode::Fault;
        return alerts_.warnings() != 0 ? Heartbeat::Mode::Warning : Heartbeat::Mode::Normal;
    }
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
    StatusReader status_;
    Heartbeat heartbeat_;
    HostProtocol protocol_;
    DroneCanNode pixhawk_;
    ISpiCard& sdCard_;
    SdLogger logger_;
    Snapshot snapshot_;
    std::uint32_t lastFastMs_ = 0;
    std::uint32_t lastReadMs_ = 0;
};

}  // namespace pdb
