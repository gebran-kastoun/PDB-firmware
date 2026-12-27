#include "fakes.hpp"
#include "pdb/monitoring_app.hpp"
#include "test.hpp"

using namespace pdb;

struct Rig {
    fake::I2cBus bus;
    fake::Serial serial;
    MonitoringApp app{bus, serial};
    std::uint32_t now = 0;
    Rig() {
        for (const auto& m : kMonitors) {
            bus.devices[m.address][Ina226::kManufacturerId] = 0x5449;
            bus.devices[m.address][Ina226::kBusVoltage] = static_cast<std::uint16_t>(m.nominalMilliVolt * 4 / 5);
        }
        app.begin(0);
    }
    void run(std::uint32_t ms) {
        for (std::uint32_t i = 0; i < ms; ++i) app.update(++now);
    }
};

TEST(registers_become_the_right_telemetry_line) {
    Rig r;
    r.bus.devices[0x40][Ina226::kShuntVoltage] = 4000;  // 10 mV in 10 mOhm = 1 A
    r.run(60);
    r.serial.incoming = "status\n";
    r.run(1);
    CHECK(r.serial.sent.rfind("$T,61,7F,00,0,0000,5200,1000,5200,0,5200,0,7300,0,8300,0,8300,0,"
                              "12000,0,24000,0,3300,0,24000,0*", 0) == 0);
}
TEST(lost_monitor_shows_as_blank_then_comes_back) {
    Rig r;
    const auto saved = r.bus.devices[0x41];
    r.bus.devices.erase(0x41);
    r.run(60);
    r.serial.incoming = "status\n";
    r.run(1);
    CHECK(r.serial.sent.find(",5200,0,,,5200,0,") != std::string::npos);
    r.bus.devices[0x41] = saved;
    r.run(200);
    CHECK(r.app.snapshot().monitors[1].valid);
}
TEST(dead_bus_still_answers_the_host) {
    Rig r;
    r.bus.failAll = true;
    r.run(200);
    r.serial.incoming = "id\n";
    r.run(1);
    CHECK(r.serial.sent.rfind("$ID,", 0) == 0);
    r.bus.failAll = false;
    r.run(2100);
    CHECK(r.app.snapshot().monitors[0].valid);
}
TEST(channel_commands_are_refused) {
    Rig r;
    r.serial.incoming = "ch 3 off\n";
    r.run(1);
    CHECK(r.serial.sent.rfind("$ERR,unavailable*", 0) == 0);
}
