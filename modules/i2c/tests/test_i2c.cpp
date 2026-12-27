#include "pdb/i2c_recovery.hpp"
#include "pdb/i2c_timing.hpp"
#include "test.hpp"

using namespace pdb;

// A device that holds SDA low until it has seen `bitsLeft` clock pulses.
class StuckBus final : public II2cLines {
public:
    explicit StuckBus(int bits, bool sclShorted = false) : bitsLeft(bits), sclShort(sclShorted) {}
    void setScl(bool released) override {
        if (released && !scl_) {
            ++clocks;
            if (bitsLeft > 0) --bitsLeft;
        }
        scl_ = released;
    }
    void setSda(bool released) override {
        if (released && !sda_ && scl_ && bitsLeft == 0) stopSeen = true;
        sda_ = released;
    }
    bool readScl() const override { return scl_ && !sclShort; }
    bool readSda() const override { return sda_ && bitsLeft == 0; }
    void halfBitDelay() override {}

    int bitsLeft;
    bool sclShort;
    int clocks = 0;
    bool stopSeen = false;

private:
    bool scl_ = true;
    bool sda_ = true;
};

TEST(healthy_bus_only_gets_a_stop) {
    StuckBus bus(0);
    CHECK(recoverI2cBus(bus));
    CHECK(bus.stopSeen);
    CHECK_EQ(bus.clocks, 1);
}
TEST(frees_a_device_stuck_mid_byte) {
    for (int bits = 1; bits <= 9; ++bits) {
        StuckBus bus(bits);
        CHECK(recoverI2cBus(bus));
        CHECK(bus.stopSeen);
    }
}
TEST(gives_up_on_a_short) {
    StuckBus sda(1000);
    CHECK(!recoverI2cBus(sda));
    CHECK(sda.clocks <= 10);
    StuckBus scl(0, true);
    CHECK(!recoverI2cBus(scl));
}
TEST(timing_meets_the_100khz_i2c_spec) {
    CHECK(kI2c100kHz.sclLowNs() >= 4700);
    CHECK(kI2c100kHz.sclHighNs() >= 4000);
    CHECK(kI2c100kHz.dataSetupNs() >= 1000 + 250);  // slowest allowed rise + setup
    CHECK(kI2c100kHz.sclLowNs() + kI2c100kHz.sclHighNs() <= 10000);
    CHECK(kI2c100kHz.sclLowNs() + kI2c100kHz.sclHighNs() >= 8000);
}
