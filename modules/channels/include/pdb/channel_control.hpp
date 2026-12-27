// Switches CH1-CH7 on and off. Index 0 = CH1.
#pragma once
#include "pdb/gpio.hpp"

namespace pdb {

class ChannelControl {
public:
    enum class Result : std::uint8_t { Ok, BadChannel, NeedsForce };

    static constexpr std::uint8_t kAllOn = 0x7F;
    static constexpr std::uint8_t kPixhawkMask = 0x03;  // CH1 and CH2

    // Assumes applySafeBootState() has run, so every channel starts on.
    explicit ChannelControl(IGpio& gpio) : gpio_(gpio) {}

    // Turning off a Pixhawk supply needs force = true, so a typo can't do it.
    Result set(std::size_t channel, bool on, bool force = false) {
        if (channel >= kChannels.size()) return Result::BadChannel;
        const auto bit = static_cast<std::uint8_t>(1u << channel);
        if (!on && (kPixhawkMask & bit) != 0 && !force) return Result::NeedsForce;
        gpio_.write(kChannels[channel].off, !on);  // OFF line is active high
        onMask_ = static_cast<std::uint8_t>(on ? (onMask_ | bit) : (onMask_ & ~bit));
        return Result::Ok;
    }
    // What we commanded, not proof of output. Use power good or the INA226 for that.
    std::uint8_t onMask() const { return onMask_; }

private:
    IGpio& gpio_;
    std::uint8_t onMask_ = kAllOn;
};

}  // namespace pdb
