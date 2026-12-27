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
    ChannelControl channels(gpio);
    CHECK(channels.set(7, false, true) == Result::BadChannel);
    CHECK_EQ(channels.onMask(), 0x7F);
    CHECK(gpio.order.empty());
}
