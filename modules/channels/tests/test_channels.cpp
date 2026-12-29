#include "fakes.hpp"
#include "pdb/boot.hpp"
#include "pdb/channel_control.hpp"
#include "test.hpp"

using namespace pdb;
using Result = ChannelControl::Result;

TEST(off_drives_only_that_channels_line_high) {
    for (std::size_t target = 0; target < kChannels.size(); ++target) {
        fake::Gpio gpio;
        applySafeBootState(gpio);
        ChannelControl channels(gpio);
        CHECK(channels.set(target, false, true) == Result::Ok);
        for (std::size_t i = 0; i < kChannels.size(); ++i) {
            CHECK_EQ(gpio.read(kChannels[i].off), i == target);
        }
        CHECK_EQ(channels.onMask(), 0x7F & ~(1 << target));
        CHECK(channels.set(target, true) == Result::Ok);
        CHECK(!gpio.read(kChannels[target].off));
        CHECK_EQ(channels.onMask(), 0x7F);
    }
}
TEST(pixhawk_supplies_need_force) {
    fake::Gpio gpio;
    applySafeBootState(gpio);
    ChannelControl channels(gpio);
    for (std::size_t i = 0; i < 2; ++i) {
        CHECK(channels.set(i, false) == Result::NeedsForce);
        CHECK(!gpio.at(kChannels[i].off).everDrivenHigh);
    }
    CHECK_EQ(channels.onMask(), 0x7F);
}
TEST(bad_channel_changes_nothing) {
    fake::Gpio gpio;
    applySafeBootState(gpio);
    ChannelControl channels(gpio);
    // Start with every OFF pin at the opposite level, so a stray write in either direction shows.
    for (const bool on : {false, true}) {
        for (std::size_t i = 0; i < kChannels.size(); ++i) channels.set(i, !on, true);
        const fake::Gpio before = gpio;
        for (const std::size_t bad : {7u, 8u, 255u}) {
            CHECK(channels.set(bad, on, true) == Result::BadChannel);
        }
        CHECK_EQ(channels.onMask(), on ? 0x00 : 0x7F);
        CHECK_EQ(gpio.order.size(), before.order.size());
        for (const Port port : {Port::A, Port::B, Port::C}) {
            for (std::uint8_t n = 0; n < 16; ++n) CHECK_EQ(gpio.read({port, n}), before.read({port, n}));
        }
    }
}
