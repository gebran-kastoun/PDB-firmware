// A second DroneCAN node plays the Pixhawk and decodes what the board really puts on the wire.
#include <cmath>
#include <deque>
#include <map>
#include <string>
#include <vector>

#include "pdb/drone_can_node.hpp"
#include "test.hpp"

using namespace pdb;

namespace {
struct Bus final : ICanPort {
    std::deque<CanFrame> toPixhawk, toBoard;
    bool connected = true;
    bool send(const CanFrame& f) override {
        if (connected) toPixhawk.push_back(f);
        return connected;
    }
    bool receive(CanFrame& f) override {
        if (toBoard.empty()) return false;
        f = toBoard.front();
        toBoard.pop_front();
        return true;
    }
};

struct Battery {
    float volt = 0, amp = 0;
    unsigned flags = 0;
    int count = 0;
    std::string name;
};

struct Pixhawk {
    CanardInstance canard{};
    alignas(8) std::uint8_t memory[8192];
    std::map<int, Battery> batteries;
    int statuses = 0, health = -1, vendor = -1;
    std::uint32_t uptime = 0;
    std::vector<std::uint8_t> nodeInfo;

    Pixhawk() {
        canardInit(&canard, memory, sizeof memory, &received, &accept, this);
        canardSetLocalNodeID(&canard, 10);
    }
    static bool accept(const CanardInstance*, std::uint64_t* sig, std::uint16_t id, CanardTransferType type,
                       std::uint8_t source) {
        if (source != 42) return false;
        if (type == CanardTransferTypeBroadcast && id == 341) *sig = 0x0F0868D0C1A7C6F1ull;
        else if (type == CanardTransferTypeBroadcast && id == 1092) *sig = 0x249C26548A711966ull;
        else if (type == CanardTransferTypeResponse && id == 1) *sig = 0xEE468A8121C46A9Eull;
        else return false;
        return true;
    }
    template <typename T>
    static T get(const CanardRxTransfer* t, std::uint32_t offset, std::uint8_t bits) {
        T v{};
        canardDecodeScalar(t, offset, bits, false, &v);
        return v;
    }
    static float getFloat(const CanardRxTransfer* t, std::uint32_t offset) {
        return canardConvertFloat16ToNativeFloat(get<std::uint16_t>(t, offset, 16));
    }
    static void received(CanardInstance* c, CanardRxTransfer* t) {
        auto& self = *static_cast<Pixhawk*>(canardGetUserReference(c));
        if (t->transfer_type == CanardTransferTypeResponse) {
            for (std::uint32_t i = 0; i < t->payload_len; ++i) {
                self.nodeInfo.push_back(get<std::uint8_t>(t, i * 8, 8));
            }
        } else if (t->data_type_id == 341) {
            ++self.statuses;
            self.uptime = get<std::uint32_t>(t, 0, 32);
            self.health = get<std::uint8_t>(t, 32, 2);
            self.vendor = get<std::uint16_t>(t, 40, 16);
        } else {
            Battery& b = self.batteries[get<std::uint8_t>(t, 144, 8)];
            CHECK(std::isnan(getFloat(t, 0)));
            b.volt = getFloat(t, 16);
            b.amp = getFloat(t, 32);
            b.flags = get<std::uint16_t>(t, 112, 11);
            CHECK_EQ(get<std::uint8_t>(t, 130, 7), 127);
            b.name.clear();
            for (std::uint32_t i = 184; i < t->payload_len * 8u; i += 8) {
                b.name += static_cast<char>(get<std::uint8_t>(t, i, 8));
            }
            ++b.count;
        }
    }
    void take(Bus& bus, std::uint32_t nowMs) {
        for (; !bus.toPixhawk.empty(); bus.toPixhawk.pop_front()) {
            const CanFrame& f = bus.toPixhawk.front();
            CanardCANFrame frame{};
            frame.id = f.id | CANARD_CAN_FRAME_EFF;
            frame.data_len = f.length;
            for (int i = 0; i < f.length; ++i) frame.data[i] = f.data[static_cast<std::size_t>(i)];
            CHECK_EQ(canardHandleRxFrame(&canard, &frame, std::uint64_t{nowMs} * 1000), 0);
        }
    }
};

DroneCanNode::UniqueId testId() {
    DroneCanNode::UniqueId id{};
    for (std::size_t i = 0; i < 12; ++i) id[i] = static_cast<std::uint8_t>(0xA0 + i);
    return id;
}
Snapshot healthy() {
    Snapshot s;
    for (std::size_t i = 0; i < s.monitors.size(); ++i) {
        s.monitors[i] = {true, kMonitors[i].nominalMilliVolt, static_cast<std::int32_t>(i) * 500 - 500};
    }
    return s;
}
void run(DroneCanNode& node, Bus& bus, Pixhawk& pixhawk, Snapshot& s, std::uint32_t from, std::uint32_t to) {
    for (std::uint32_t t = from; t < to; t += 5) {
        s.uptimeMs = t;
        node.update(t, s);
        pixhawk.take(bus, t);
    }
}
bool near(float a, float b) { return std::fabs(a - b) < 0.02f; }
}  // namespace

TEST(pixhawk_receives_every_rail_with_the_right_values) {
    Bus bus;
    DroneCanNode node(bus, testId());
    Pixhawk pixhawk;
    Snapshot s = healthy();
    run(node, bus, pixhawk, s, 0, 5000);
    CHECK_EQ(pixhawk.batteries.size(), 10u);
    for (std::size_t i = 0; i < kMonitors.size(); ++i) {
        const Battery& b = pixhawk.batteries[DroneCanNode::batteryId(i)];
        CHECK(near(b.volt, kMonitors[i].nominalMilliVolt / 1000.0f));
        CHECK(near(b.amp, s.monitors[i].milliAmp / 1000.0f));
        CHECK_EQ(b.flags, 1u);
        CHECK(b.count >= 4 && b.count <= 5);
        CHECK(b.name == std::string("PDB ") + kMonitors[i].name);
    }
    CHECK(pixhawk.batteries[0].name == "PDB VIN_24V");
    CHECK_EQ(pixhawk.statuses, 5);
    CHECK_EQ(pixhawk.health, 0);
    CHECK_EQ(pixhawk.uptime, 4u);
}
TEST(warnings_and_lost_monitors_are_visible) {
    Bus bus;
    DroneCanNode node(bus, testId());
    Pixhawk pixhawk;
    Snapshot s = healthy();
    s.warningMask = 0x0008;  // CH4
    run(node, bus, pixhawk, s, 0, 2000);
    CHECK_EQ(pixhawk.health, 1);
    CHECK_EQ(pixhawk.vendor, 8);
    CHECK_EQ(pixhawk.batteries[4].flags, 33u);
    CHECK_EQ(pixhawk.batteries[3].flags, 1u);
    s.monitors[2].valid = false;
    pixhawk.batteries.clear();
    run(node, bus, pixhawk, s, 2000, 4000);
    CHECK_EQ(pixhawk.batteries.count(3), 0u);
    CHECK_EQ(pixhawk.batteries.size(), 9u);
    CHECK_EQ(pixhawk.health, 2);
}
TEST(answers_node_info_requests) {
    Bus bus;
    DroneCanNode node(bus, testId());
    Pixhawk pixhawk;
    Snapshot s = healthy();
    std::uint8_t transferId = 5;
    canardRequestOrRespond(&pixhawk.canard, 42, 0xEE468A8121C46A9Eull, 1, &transferId, 16, CanardRequest,
                           nullptr, 0);
    for (; const auto* f = canardPeekTxQueue(&pixhawk.canard); canardPopTxQueue(&pixhawk.canard)) {
        CanFrame out;
        out.id = f->id & CANARD_CAN_EXT_ID_MASK;
        out.length = f->data_len;
        for (int i = 0; i < f->data_len; ++i) out.data[static_cast<std::size_t>(i)] = f->data[i];
        bus.toBoard.push_back(out);
    }
    run(node, bus, pixhawk, s, 1000, 1050);  // libcanard treats time 0 as "not started"
    CHECK_EQ(pixhawk.nodeInfo.size(), 41u + 13u);
    if (pixhawk.nodeInfo.size() == 54) {
        CHECK_EQ(pixhawk.nodeInfo[24], 0xA0);
        CHECK(std::string(pixhawk.nodeInfo.begin() + 41, pixhawk.nodeInfo.end()) == "org.cuair.pdb");
    }
}
TEST(unplugged_bus_does_not_build_up_stale_data) {
    Bus bus;
    DroneCanNode node(bus, testId());
    Pixhawk pixhawk;
    Snapshot s = healthy();
    bus.connected = false;
    run(node, bus, pixhawk, s, 0, 60000);
    for (auto& m : s.monitors) m.milliVolt = 1000;
    run(node, bus, pixhawk, s, 60000, 61000);
    bus.connected = true;
    run(node, bus, pixhawk, s, 61000, 63000);
    CHECK_EQ(pixhawk.batteries.size(), 10u);
    for (const auto& b : pixhawk.batteries) CHECK(near(b.second.volt, 1.0f));
    CHECK(pixhawk.statuses >= 2);
}
