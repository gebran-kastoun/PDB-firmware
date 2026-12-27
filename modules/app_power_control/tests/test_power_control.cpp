#include "fakes.hpp"
#include "pdb/boot.hpp"
#include "pdb/power_control_app.hpp"
#include "test.hpp"

using namespace pdb;

struct Rig {
    fake::Gpio gpio;
    fake::Serial serial;
    std::uint32_t now = 0;
    PowerControlApp app{gpio, serial};
    Rig() {
        applySafeBootState(gpio);
        gpio.setInput(kLogic3v3PowerGood, true);
        run(100);
    }
    void run(std::uint32_t ms) {
        for (std::uint32_t i = 0; i < ms; ++i) {
            // Simulated regulators: power good follows the OFF line. CH7 reports no fault.
            for (const auto& c : kChannels) {
                gpio.setInput(c.status, c.statusKind == StatusKind::FaultN || !gpio.read(c.off));
            }
            app.update(++now);
        }
    }
    std::string send(const char* text) {
        serial.sent.clear();
        serial.incoming = text;
        run(1);
        return serial.sent;
    }
};

TEST(host_switches_a_channel_and_sees_power_good_drop) {
    Rig r;
    CHECK(r.send("status\n").find(",7F,7F,1,0000,") != std::string::npos);
    CHECK(r.send("ch 4 off\n").rfind("$OK*", 0) == 0);
    CHECK(r.gpio.read(kChannels[3].off));
    r.run(50);
    CHECK(r.send("status\n").find(",77,77,1,0000,") != std::string::npos);
    r.send("ch 4 on\n");
    r.run(50);
    CHECK(r.send("status\n").find(",7F,7F,1,0000,") != std::string::npos);
}
TEST(pixhawk_supply_only_turns_off_with_force) {
    Rig r;
    CHECK(r.send("ch 1 off\n").rfind("$ERR,needs-force*", 0) == 0);
    CHECK(!r.gpio.at(kChannels[0].off).everDrivenHigh);
    CHECK(r.send("ch 1 off force\n").rfind("$OK*", 0) == 0);
    CHECK(r.gpio.read(kChannels[0].off));
}
