#include "fakes.hpp"
#include "pdb/status_reader.hpp"
#include "test.hpp"

using namespace pdb;

static void allGood(fake::Gpio& gpio) {
    for (const auto& c : kChannels) gpio.setInput(c.status, true);
    gpio.setInput(kLogic3v3PowerGood, true);
}
static void updates(StatusReader& s, int n) {
    for (int i = 0; i < n; ++i) s.update();
}

TEST(starts_bad_until_proven_good) {
    fake::Gpio gpio;
    allGood(gpio);
    StatusReader s(gpio);
    CHECK_EQ(s.channelGoodMask(), 0);
    updates(s, 2);
    CHECK_EQ(s.channelGoodMask(), 0);
    updates(s, 1);
    CHECK_EQ(s.channelGoodMask(), 0x7F);
    CHECK(s.logicGood());
}
TEST(each_pin_maps_to_its_own_channel) {
    for (std::size_t i = 0; i < kChannels.size(); ++i) {
        fake::Gpio gpio;
        allGood(gpio);
        gpio.setInput(kChannels[i].status, false);
        StatusReader s(gpio);
        updates(s, 3);
        CHECK_EQ(s.channelGoodMask(), 0x7F & ~(1 << i));
        CHECK(s.logicGood());
    }
}
TEST(short_glitch_is_ignored) {
    fake::Gpio gpio;
    allGood(gpio);
    StatusReader s(gpio);
    updates(s, 3);
    for (int i = 0; i < 10; ++i) {
        gpio.setInput(kChannels[3].status, false);
        updates(s, 2);
        gpio.setInput(kChannels[3].status, true);
        updates(s, 1);
        CHECK_EQ(s.channelGoodMask(), 0x7F);
    }
}
