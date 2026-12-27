#include "pdb/drone_can_node.hpp"

#include <cmath>
#include <cstring>

namespace pdb {
namespace {

// IDs and signatures from github.com/dronecan/DSDL. A wrong signature makes the
// Pixhawk silently ignore the message.
constexpr std::uint16_t kNodeStatusId = 341;
constexpr std::uint64_t kNodeStatusSignature = 0x0F0868D0C1A7C6F1ull;
constexpr std::uint8_t kGetNodeInfoId = 1;
constexpr std::uint64_t kGetNodeInfoSignature = 0xEE468A8121C46A9Eull;
constexpr std::uint16_t kBatteryInfoId = 1092;
constexpr std::uint64_t kBatteryInfoSignature = 0x249C26548A711966ull;

constexpr std::uint32_t kStatusPeriodMs = 1000;                                   // required by the spec
constexpr std::uint32_t kBatteryPeriodMs = 1000 / std::uint32_t{kMonitors.size()};  // each at 1 Hz
constexpr std::uint32_t kStaleMs = 500;

constexpr std::uint8_t kHealthOk = 0;
constexpr std::uint8_t kHealthWarning = 1;
constexpr std::uint8_t kHealthError = 2;
constexpr std::uint16_t kFlagInUse = 1;
constexpr std::uint16_t kFlagOverload = 32;
constexpr std::uint8_t kUnknownPercent = 127;

constexpr char kNodeName[] = "org.cuair.pdb";
constexpr char kModelPrefix[] = "PDB ";

class BitWriter {
public:
    explicit BitWriter(std::uint8_t* out) : out_(out) {}
    template <typename T>
    BitWriter& add(T value, std::uint8_t bits) {
        canardEncodeScalar(out_, offset_, bits, &value);
        offset_ += bits;
        return *this;
    }
    BitWriter& addFloat16(float value) { return add(canardConvertNativeFloatToFloat16(value), 16); }
    BitWriter& addText(const char* text) {
        while (*text != '\0') add(static_cast<std::uint8_t>(*text++), 8);
        return *this;
    }
    std::size_t bytes() const { return (offset_ + 7) / 8; }

private:
    std::uint8_t* out_;
    std::uint32_t offset_ = 0;
};

}  // namespace

DroneCanNode::DroneCanNode(ICanPort& port, const UniqueId& uniqueId, std::uint8_t nodeId)
    : port_(port), uniqueId_(uniqueId) {
    canardInit(&canard_, memory_.data(), memory_.size(), &onTransfer, &shouldAccept, this);
    canardSetLocalNodeID(&canard_, nodeId);
}

bool DroneCanNode::shouldAccept(const CanardInstance*, std::uint64_t* signature, std::uint16_t typeId,
                                CanardTransferType type, std::uint8_t) {
    if (type != CanardTransferTypeRequest || typeId != kGetNodeInfoId) return false;
    *signature = kGetNodeInfoSignature;
    return true;
}

void DroneCanNode::onTransfer(CanardInstance* canard, CanardRxTransfer* transfer) {
    static_cast<DroneCanNode*>(canardGetUserReference(canard))->answerNodeInfo(*transfer);
}

std::size_t DroneCanNode::encodeStatus(std::uint8_t* out) const {
    BitWriter w(out);
    w.add(uptimeSec_, 32).add(health_, 2);
    w.add(std::uint8_t{0}, 3).add(std::uint8_t{0}, 3);  // operational, no sub-mode
    w.add(warnings_, 16);                                // vendor code = overcurrent warning mask
    return w.bytes();
}

void DroneCanNode::publishStatus() {
    std::uint8_t payload[7] = {};
    const auto length = encodeStatus(payload);
    canardBroadcast(&canard_, kNodeStatusSignature, kNodeStatusId, &statusTransferId_,
                    CANARD_TRANSFER_PRIORITY_LOW, payload, static_cast<std::uint16_t>(length));
}

void DroneCanNode::publishBattery(std::size_t monitor, const MonitorReading& reading, bool warning) {
    std::uint8_t payload[23 + 31] = {};
    BitWriter w(payload);
    w.addFloat16(NAN);  // temperature: not measured
    w.addFloat16(static_cast<float>(reading.milliVolt) / 1000.0f);
    w.addFloat16(static_cast<float>(reading.milliAmp) / 1000.0f);
    w.addFloat16(NAN).addFloat16(NAN).addFloat16(NAN);  // average power, remaining, full capacity
    w.addFloat16(0.0f);                                 // hours to charge: not charging
    w.add(static_cast<std::uint16_t>(kFlagInUse | (warning ? kFlagOverload : 0)), 11);
    w.add(kUnknownPercent, 7).add(kUnknownPercent, 7).add(kUnknownPercent, 7);
    w.add(batteryId(monitor), 8).add(std::uint32_t{0}, 32);
    w.addText(kModelPrefix).addText(kMonitors[monitor].name);
    canardBroadcast(&canard_, kBatteryInfoSignature, kBatteryInfoId, &batteryTransferId_,
                    CANARD_TRANSFER_PRIORITY_MEDIUM, payload, static_cast<std::uint16_t>(w.bytes()));
}

void DroneCanNode::answerNodeInfo(const CanardRxTransfer& request) {
    std::uint8_t payload[7 + 15 + 18 + 1 + sizeof kNodeName] = {};
    BitWriter w(payload + encodeStatus(payload));
    w.add(std::uint8_t{0}, 8).add(std::uint8_t{1}, 8).add(std::uint8_t{0}, 8);  // software 0.1
    w.add(std::uint32_t{0}, 32).add(std::uint64_t{0}, 64);                       // commit, CRC: not set
    w.add(std::uint8_t{2}, 8).add(std::uint8_t{1}, 8);                           // hardware 2.1
    for (std::uint8_t b : uniqueId_) w.add(b, 8);
    w.add(std::uint8_t{0}, 8);  // no certificate
    w.addText(kNodeName);
    std::uint8_t transferId = request.transfer_id;
    canardRequestOrRespond(&canard_, request.source_node_id, kGetNodeInfoSignature, kGetNodeInfoId,
                           &transferId, request.priority, CanardResponse, payload,
                           static_cast<std::uint16_t>(7 + w.bytes()));
}

// Sends what fits. If nothing gets out for a while (cable unplugged, Pixhawk off), drops the
// queue so old readings aren't sent as if they were new.
void DroneCanNode::flush(std::uint32_t nowMs) {
    const CanardCANFrame* next = canardPeekTxQueue(&canard_);
    if (next == nullptr) lastSentMs_ = nowMs;
    while (next != nullptr) {
        CanFrame frame;
        frame.id = next->id & CANARD_CAN_EXT_ID_MASK;
        frame.length = next->data_len;
        std::memcpy(frame.data.data(), next->data, next->data_len);
        if (!port_.send(frame)) {
            if (nowMs - lastSentMs_ < kStaleMs) return;
        } else {
            lastSentMs_ = nowMs;
        }
        canardPopTxQueue(&canard_);
        next = canardPeekTxQueue(&canard_);
    }
}

void DroneCanNode::update(std::uint32_t nowMs, const Snapshot& snapshot) {
    if (!started_) {
        started_ = true;
        lastStatusMs_ = nowMs - kStatusPeriodMs;
        lastBatteryMs_ = nowMs;
        lastSentMs_ = nowMs;
    }
    uptimeSec_ = snapshot.uptimeMs / 1000;
    warnings_ = snapshot.warningMask;
    health_ = warnings_ != 0 ? kHealthWarning : kHealthOk;
    for (const auto& m : snapshot.monitors) {
        if (!m.valid) health_ = kHealthError;
    }

    CanFrame in;
    while (port_.receive(in)) {
        CanardCANFrame frame{};
        frame.id = in.id | CANARD_CAN_FRAME_EFF;
        frame.data_len = in.length;
        std::memcpy(frame.data, in.data.data(), in.length);
        canardHandleRxFrame(&canard_, &frame, std::uint64_t{nowMs} * 1000);
    }

    if (nowMs - lastStatusMs_ >= kStatusPeriodMs) {
        lastStatusMs_ = nowMs;
        publishStatus();
        canardCleanupStaleTransfers(&canard_, std::uint64_t{nowMs} * 1000);
    }
    if (nowMs - lastBatteryMs_ >= kBatteryPeriodMs) {
        lastBatteryMs_ = nowMs;
        const MonitorReading& reading = snapshot.monitors[nextMonitor_];
        // An unreadable monitor goes quiet, so the Pixhawk sees it as lost instead of as 0 V.
        if (reading.valid) {
            publishBattery(nextMonitor_, reading, ((warnings_ >> nextMonitor_) & 1) != 0);
        }
        nextMonitor_ = (nextMonitor_ + 1) % kMonitors.size();
    }
    flush(nowMs);
}

}  // namespace pdb
