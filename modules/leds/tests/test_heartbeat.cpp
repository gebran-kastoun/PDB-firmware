#include "fakes.hpp"
#include "pdb/heartbeat.hpp"
#include "test.hpp"

using pdb::Heartbeat;

static int litMs(Heartbeat::Mode mode, std::uint32_t start, std::uint32_t duration, int& flashes) {
    fake::Gpio gpio;
    Heartbeat led(gpio);
    led.setMode(mode);
    int lit = 0;
    bool last = false;
    flashes = 0;
    for (std::uint32_t t = 0; t < duration; ++t) {
        led.update(start + t);
        const bool on = !gpio.read(pdb::kHeartbeatN);
        lit += on ? 1 : 0;
        flashes += (on && !last) ? 1 : 0;
        last = on;
    }
    return lit;
}

TEST(normal_blinks_once_a_second) {
    int flashes = 0;
    CHECK_EQ(litMs(Heartbeat::Mode::Normal, 0, 10000, flashes), 5000);
    CHECK_EQ(flashes, 10);
}
TEST(warning_blinks_five_times_a_second) {
    int flashes = 0;
    litMs(Heartbeat::Mode::Warning, 0, 10000, flashes);
    CHECK_EQ(flashes, 50);
}
TEST(fault_double_flashes) {
    int flashes = 0;
    CHECK_EQ(litMs(Heartbeat::Mode::Fault, 0, 12000, flashes), 2000);
    CHECK_EQ(flashes, 20);
}
TEST(keeps_blinking_when_the_clock_wraps) {
    int flashes = 0;
    CHECK_EQ(litMs(Heartbeat::Mode::Normal, 0xFFFFFFFFu - 4999u, 10000, flashes), 5000);
    CHECK_EQ(flashes, 10);
}
