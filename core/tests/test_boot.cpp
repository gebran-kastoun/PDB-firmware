#include "fakes.hpp"
#include "pdb/boot.hpp"
#include "test.hpp"

using namespace pdb;
using Mode = fake::Gpio::Mode;

TEST(boot_never_switches_a_channel_off) {
    fake::Gpio gpio;
    applySafeBootState(gpio);
    for (const auto& c : kChannels) {
        CHECK(gpio.at(c.off).mode == Mode::Output);
        CHECK(!gpio.read(c.off));
        CHECK(!gpio.at(c.off).everDrivenHigh);
    }
}

TEST(boot_sets_off_lines_before_anything_else) {
    fake::Gpio gpio;
    applySafeBootState(gpio);
    CHECK(gpio.order.size() >= kChannels.size());
    for (std::size_t i = 0; i < kChannels.size(); ++i) CHECK(gpio.order[i] == kChannels[i].off);
}

TEST(boot_makes_status_and_alert_pins_inputs) {
    fake::Gpio gpio;
    applySafeBootState(gpio);
    for (const auto& c : kChannels) CHECK(gpio.at(c.status).mode == Mode::Input);
    for (Pin p : kAlertLines) CHECK(gpio.at(p).mode == Mode::Input);
    CHECK(gpio.at(kLogic3v3PowerGood).mode == Mode::Input);
}

TEST(boot_leaves_debug_and_boot0_pins_alone) {
    fake::Gpio gpio;
    applySafeBootState(gpio);
    for (Pin p : kReservedPins) CHECK(gpio.at(p).mode == Mode::Unset);
}

TEST(boot_leaves_heartbeat_led_off) {
    fake::Gpio gpio;
    applySafeBootState(gpio);
    CHECK(gpio.at(kHeartbeatN).mode == Mode::Output);
    CHECK(gpio.read(kHeartbeatN));  // active low
}
