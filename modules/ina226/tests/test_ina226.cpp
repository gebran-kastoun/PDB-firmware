#include "fakes.hpp"
#include "pdb/ina226.hpp"
#include "test.hpp"

using namespace pdb;

static fake::I2cBus fullBoard() {
    fake::I2cBus bus;
    for (const auto& m : kMonitors) bus.devices[m.address][Ina226::kManufacturerId] = 0x5449;
    return bus;
}

TEST(datasheet_example_converts_correctly) {
    // SBOS547C design example: 2 mOhm shunt, 20 mV across it = 10 A; 11.98 V bus = 9584 counts.
    CHECK_EQ(Ina226::toMilliAmp(8000, 2000), 10000);
    CHECK_EQ(Ina226::toMilliVolt(9584), 11980);
}
TEST(negative_current_works) {
    CHECK_EQ(Ina226::toMilliAmp(-8000, 2000), -10000);
    CHECK_EQ(Ina226::toMilliAmp(static_cast<std::int16_t>(0x8300), 10000), -8000);  // -80 mV
}
TEST(full_scale_does_not_overflow) {
    CHECK_EQ(Ina226::toMilliAmp(32767, 2000), 40959);
    CHECK_EQ(Ina226::toMilliAmp(-32768, 2000), -40960);
    CHECK_EQ(Ina226::toAlertLimit(1000000, 20000), 0x7FFF);
    CHECK_EQ(Ina226::toAlertLimit(-5, 2000), 0);
}
TEST(begin_sets_up_every_monitor_with_its_own_limit) {
    auto bus = fullBoard();
    MonitorBank bank(bus);
    CHECK_EQ(bank.begin(), 0x3FF);
    for (std::size_t i = 0; i < kMonitors.size(); ++i) {
        auto& regs = bus.devices[kMonitors[i].address];
        CHECK_EQ(regs[Ina226::kConfig], 0x4527);
        CHECK_EQ(regs[Ina226::kMaskEnable], 0x8001);
        const auto limit = static_cast<std::int16_t>(regs[Ina226::kAlertLimit]);
        CHECK_EQ(Ina226::toMilliAmp(limit, kMonitors[i].shuntMicroOhm), kWarnMilliAmp[i]);
    }
}
TEST(readings_land_on_the_right_channel) {
    auto bus = fullBoard();
    MonitorBank bank(bus);
    bank.begin();
    bus.devices[0x49][Ina226::kShuntVoltage] = 800;   // CH5_TILT_R: 1 A in 2 mOhm
    bus.devices[0x49][Ina226::kBusVoltage] = 6640;    // 8.3 V
    Snapshot s;
    bank.readAll(s);
    CHECK(s.monitors[5].valid);
    CHECK_EQ(s.monitors[5].milliAmp, 1000);
    CHECK_EQ(s.monitors[5].milliVolt, 8300);
    CHECK_EQ(s.monitors[4].milliAmp, 0);
}
TEST(wrong_chip_is_rejected) {
    auto bus = fullBoard();
    bus.devices[0x40][Ina226::kManufacturerId] = 0x1234;
    MonitorBank bank(bus);
    CHECK_EQ(bank.begin(), 0x3FE);
}
TEST(lost_monitor_reads_invalid_then_recovers) {
    auto bus = fullBoard();
    MonitorBank bank(bus);
    bank.begin();
    const auto saved = bus.devices[0x44];
    bus.devices.erase(0x44);
    Snapshot s;
    s.monitors[4].milliAmp = 999;  // stale value must not survive
    bank.readAll(s);
    CHECK(!s.monitors[4].valid);
    CHECK_EQ(s.monitors[4].milliAmp, 0);
    CHECK(s.monitors[5].valid);
    bus.devices[0x44] = saved;
    bus.devices[0x44][Ina226::kAlertLimit] = 0;  // it lost power, so it lost its settings
    bank.readAll(s);
    bank.readAll(s);
    CHECK(s.monitors[4].valid);
    CHECK(bus.devices[0x44][Ina226::kAlertLimit] != 0);
}
TEST(alert_flag_is_reported) {
    auto bus = fullBoard();
    MonitorBank bank(bus);
    bank.begin();
    bool over = true;
    CHECK(bank.readAlert(2, over));
    CHECK(!over);
    bus.devices[0x42][Ina226::kMaskEnable] |= 0x0010;
    CHECK(bank.readAlert(2, over));
    CHECK(over);
    bus.failAll = true;
    CHECK(!bank.readAlert(2, over));
    CHECK(!bank.readAlert(10, over));
}
