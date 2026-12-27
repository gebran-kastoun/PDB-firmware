#include <cmath>
#include <map>

#include "fakes.hpp"
#include "pdb/pixhawk_app.hpp"
#include "test.hpp"

using namespace pdb;

namespace {
struct Volts {
    std::map<int, float> volt, amp;
};
// Receives BatteryInfo the way a Pixhawk would.
struct PixhawkPort final : ICanPort {
    CanardInstance rx{};
    alignas(8) std::uint8_t memory[4096];
    Volts got;
    PixhawkPort() {
        canardInit(&rx, memory, sizeof memory,
                   [](CanardInstance* c, CanardRxTransfer* t) {
                       auto& out = *static_cast<Volts*>(canardGetUserReference(c));
                       std::uint8_t id = 0;
                       std::uint16_t v = 0, a = 0;
                       canardDecodeScalar(t, 144, 8, false, &id);
                       canardDecodeScalar(t, 16, 16, false, &v);
                       canardDecodeScalar(t, 32, 16, false, &a);
                       out.volt[id] = canardConvertFloat16ToNativeFloat(v);
                       out.amp[id] = canardConvertFloat16ToNativeFloat(a);
                   },
                   [](const CanardInstance*, std::uint64_t* sig, std::uint16_t id, CanardTransferType,
                      std::uint8_t) {
                       *sig = 0x249C26548A711966ull;
                       return id == 1092;
                   },
                   &got);
        canardSetLocalNodeID(&rx, 10);
    }
    bool send(const CanFrame& f) override {
        CanardCANFrame frame{};
        frame.id = f.id | CANARD_CAN_FRAME_EFF;
        frame.data_len = f.length;
        for (std::size_t i = 0; i < f.length; ++i) frame.data[i] = f.data[i];
        canardHandleRxFrame(&rx, &frame, 1000000);
        return true;
    }
    bool receive(CanFrame&) override { return false; }
};
}  // namespace

TEST(sensor_registers_reach_the_pixhawk) {
    fake::I2cBus bus;
    for (const auto& m : kMonitors) {
        bus.devices[m.address][Ina226::kManufacturerId] = 0x5449;
        bus.devices[m.address][Ina226::kBusVoltage] = static_cast<std::uint16_t>(m.nominalMilliVolt * 4 / 5);
        bus.devices[m.address][Ina226::kShuntVoltage] =
            static_cast<std::uint16_t>(500 * m.shuntMicroOhm / 2500);  // 0.5 A
    }
    PixhawkPort port;
    PixhawkApp app(bus, port, {});
    app.begin(0);
    for (std::uint32_t t = 1; t < 3000; ++t) app.update(t);
    CHECK_EQ(port.got.volt.size(), 10u);
    for (std::size_t i = 0; i < kMonitors.size(); ++i) {
        const int id = DroneCanNode::batteryId(i);
        CHECK(std::fabs(port.got.volt[id] - kMonitors[i].nominalMilliVolt / 1000.0f) < 0.02f);
        CHECK(std::fabs(port.got.amp[id] - 0.5f) < 0.002f);
    }
}
