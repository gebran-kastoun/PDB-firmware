// Debounced power-good (CH1-CH6, 3V3) and eFuse fault (CH7) inputs.
#pragma once
#include "pdb/gpio.hpp"

namespace pdb {

class StatusReader {
public:
    static constexpr int kSamples = 3;  // must agree this many times in a row

    explicit StatusReader(const IGpio& gpio) : gpio_(gpio) {}

    // Call at a steady rate, e.g. every 10 ms. Everything reads "bad" until proven good.
    void update() {
        std::uint8_t raw = 0;
        for (std::size_t i = 0; i < kChannels.size(); ++i) {
            // Both kinds are high when healthy: power good, or no fault (active low).
            if (gpio_.read(kChannels[i].status)) raw = static_cast<std::uint8_t>(raw | (1u << i));
        }
        if (gpio_.read(kLogic3v3PowerGood)) raw = static_cast<std::uint8_t>(raw | kLogicBit);

        for (int i = 0; i < 8; ++i) {
            const auto bit = static_cast<std::uint8_t>(1u << i);
            if (((raw ^ good_) & bit) == 0) {
                count_[static_cast<std::size_t>(i)] = 0;
            } else if (++count_[static_cast<std::size_t>(i)] >= kSamples) {
                good_ = static_cast<std::uint8_t>(good_ ^ bit);
                count_[static_cast<std::size_t>(i)] = 0;
            }
        }
    }
    // Bit 0 = CH1. CH7's bit only means "no eFuse fault": it stays set when CH7 is off.
    std::uint8_t channelGoodMask() const { return static_cast<std::uint8_t>(good_ & ~kLogicBit); }
    bool logicGood() const { return (good_ & kLogicBit) != 0; }

private:
    static constexpr std::uint8_t kLogicBit = 0x80;

    const IGpio& gpio_;
    std::array<std::uint8_t, 8> count_{};
    std::uint8_t good_ = 0;
};

}  // namespace pdb
