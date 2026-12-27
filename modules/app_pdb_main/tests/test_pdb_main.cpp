#include "fakes.hpp"
#include "pdb/boot.hpp"
#include "pdb/pdb_app.hpp"
#include "test.hpp"

using namespace pdb;

// INA226s that compare current with their programmed limit and latch the ALERT line,
// like the real chips.
class SimBus final : public II2cBus {
public:
    explicit SimBus(fake::Gpio& g) : gpio(g) {
        for (const auto& m : kMonitors) regs.devices[m.address][Ina226::kManufacturerId] = 0x5449;
        convert();
    }
    void setMilliAmp(std::size_t i, std::int32_t mA) {
        regs.devices[kMonitors[i].address][Ina226::kShuntVoltage] =
            static_cast<std::uint16_t>(mA * kMonitors[i].shuntMicroOhm / 2500);
    }
    void convert() {
        for (Pin p : kAlertLines) gpio.setInput(p, true);
        for (const auto& m : kMonitors) {
            auto& r = regs.devices[m.address];
            const bool over = static_cast<std::int16_t>(r[Ina226::kShuntVoltage]) >
                              static_cast<std::int16_t>(r[Ina226::kAlertLimit]);
            if ((r[Ina226::kMaskEnable] & 0x8000) != 0 && over) r[Ina226::kMaskEnable] |= 0x0010;
            if ((r[Ina226::kMaskEnable] & 0x0010) != 0) gpio.setInput(m.alert, false);
        }
    }
    bool write(std::uint8_t a, const std::uint8_t* d, std::size_t n) override { return regs.write(a, d, n); }
    bool writeRead(std::uint8_t a, const std::uint8_t* tx, std::size_t tn, std::uint8_t* rx,
                   std::size_t rn) override {
        const bool ok = regs.writeRead(a, tx, tn, rx, rn);
        if (tx[0] == Ina226::kMaskEnable) regs.devices[a][Ina226::kMaskEnable] &= 0xFFEF;
        return ok;
    }
    fake::Gpio& gpio;
    fake::I2cBus regs;
};

struct CanPort final : ICanPort {
    int sent = 0;
    bool connected = true;
    bool send(const CanFrame&) override {
        sent += connected ? 1 : 0;
        return connected;
    }
    bool receive(CanFrame&) override { return false; }
};

struct Rig {
    fake::Gpio gpio;
    SimBus bus{gpio};
    fake::Serial serial;
    CanPort can;
    PdbApp app{gpio, bus, serial, can, {}};
    std::uint32_t now = 0;
    int flashes = 0;
    Rig() {
        applySafeBootState(gpio);
        gpio.setInput(kLogic3v3PowerGood, true);
        app.begin(0);
        run(100);
    }
    void run(std::uint32_t ms) {
        flashes = 0;
        for (std::uint32_t i = 0; i < ms; ++i) {
            for (const auto& c : kChannels) {
                gpio.setInput(c.status, c.statusKind == StatusKind::FaultN || !gpio.read(c.off));
            }
            if (now % 35 == 0) bus.convert();
            const bool wasOff = gpio.read(kHeartbeatN);
            app.update(++now);
            flashes += (wasOff && !gpio.read(kHeartbeatN)) ? 1 : 0;
        }
    }
    std::string send(const char* text) {
        serial.sent.clear();
        serial.incoming = text;
        run(1);
        return serial.sent;
    }
};

TEST(healthy_board_reports_everything_good) {
    Rig r;
    CHECK(r.send("status\n").find(",7F,7F,1,0000,") != std::string::npos);
    r.run(10000);
    CHECK_EQ(r.flashes, 10);  // normal heartbeat
    CHECK(r.can.sent > 100);
}
TEST(overcurrent_warns_everywhere_but_keeps_power_on) {
    Rig r;
    r.bus.setMilliAmp(3, 18000);
    r.run(200);
    CHECK(r.send("status\n").find(",7F,7F,1,0008,") != std::string::npos);
    r.run(10000);
    CHECK_EQ(r.flashes, 50);  // warning heartbeat
    for (const auto& c : kChannels) CHECK(!r.gpio.at(c.off).everDrivenHigh);
}
TEST(turning_a_channel_off_on_purpose_is_not_a_fault) {
    Rig r;
    CHECK(r.send("ch 6 off\n").rfind("$OK*", 0) == 0);
    r.run(100);
    CHECK(r.send("status\n").find(",5F,5F,1,0000,") != std::string::npos);
    r.run(10000);
    CHECK_EQ(r.flashes, 10);
}
TEST(dead_i2c_and_can_leave_control_working) {
    Rig r;
    r.bus.regs.failAll = true;
    r.can.connected = false;
    r.run(3000);
    CHECK(r.send("ch 3 off\n").rfind("$OK*", 0) == 0);
    CHECK(r.gpio.read(kChannels[2].off));
    r.run(12000);
    CHECK_EQ(r.flashes, 20);  // fault heartbeat
}
