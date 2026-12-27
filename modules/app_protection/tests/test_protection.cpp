#include "fakes.hpp"
#include "pdb/boot.hpp"
#include "pdb/protection_app.hpp"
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

struct Rig {
    fake::Gpio gpio;
    SimBus bus{gpio};
    fake::Serial serial;
    ProtectionApp app{gpio, bus, serial};
    std::uint32_t now = 0;
    Rig() {
        applySafeBootState(gpio);
        app.begin(0);
    }
    void run(std::uint32_t ms) {
        for (std::uint32_t i = 0; i < ms; ++i) {
            if (now % 35 == 0) bus.convert();
            app.update(++now);
        }
    }
    std::string warnings() {
        serial.sent.clear();
        serial.incoming = "status\n";
        run(1);
        std::size_t at = 0;
        for (int i = 0; i < 5; ++i) at = serial.sent.find(',', at) + 1;
        return serial.sent.substr(at, 4);
    }
};

TEST(each_monitor_warns_just_above_its_limit_only) {
    for (std::size_t i = 0; i < kMonitors.size(); ++i) {
        Rig r;
        r.bus.setMilliAmp(i, kWarnMilliAmp[i] * 98 / 100);
        r.run(200);
        CHECK(r.warnings() == "0000");
        r.bus.setMilliAmp(i, kWarnMilliAmp[i] * 102 / 100);
        r.run(200);
        CHECK_EQ(std::stoi(r.warnings(), nullptr, 16), 1 << i);
    }
}
TEST(overcurrent_never_switches_a_channel_off) {
    Rig r;
    for (std::size_t i = 0; i < kMonitors.size(); ++i) r.bus.setMilliAmp(i, kWarnMilliAmp[i] * 11 / 10);
    r.run(5000);
    CHECK(r.warnings() == "03FF");
    for (const auto& c : kChannels) CHECK(!r.gpio.at(c.off).everDrivenHigh);
}
TEST(clear_works_only_once_the_overload_is_gone) {
    Rig r;
    r.bus.setMilliAmp(3, 18000);
    r.run(200);
    CHECK(r.warnings() == "0008");
    r.serial.incoming = "clear\n";
    r.run(200);
    CHECK(r.warnings() == "0008");
    r.bus.setMilliAmp(3, 1000);
    r.run(200);
    CHECK(r.warnings() == "0008");
    r.serial.incoming = "clear\n";
    r.run(200);
    CHECK(r.warnings() == "0000");
}
