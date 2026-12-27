// Heartbeat LED D1019, the only LED the MCU controls. The power-good LEDs are hardware-driven.
#pragma once
#include "pdb/gpio.hpp"

namespace pdb {

class Heartbeat {
public:
    enum class Mode : std::uint8_t {
        Normal,   // slow blink, 1 s period
        Warning,  // fast blink, 0.2 s period
        Fault,    // two short flashes every 1.2 s
    };

    explicit Heartbeat(IGpio& gpio) : gpio_(gpio) {}
    void setMode(Mode mode) { mode_ = mode; }
    // Call every loop. Works across the 49-day millisecond counter wrap.
    void update(std::uint32_t nowMs) {
        if (!started_) {
            started_ = true;
            startMs_ = nowMs;
        }
        const std::uint32_t period = periodMs();
        while (nowMs - startMs_ >= period) startMs_ += period * ((nowMs - startMs_) / period);
        gpio_.write(kHeartbeatN, !isLit(nowMs - startMs_));  // active low
    }

private:
    std::uint32_t periodMs() const {
        switch (mode_) {
            case Mode::Warning: return 200;
            case Mode::Fault: return 1200;
            case Mode::Normal: break;
        }
        return 1000;
    }
    bool isLit(std::uint32_t t) const {
        switch (mode_) {
            case Mode::Warning: return t < 100;
            case Mode::Fault: return t < 100 || (t >= 200 && t < 300);
            case Mode::Normal: break;
        }
        return t < 500;
    }

    IGpio& gpio_;
    std::uint32_t startMs_ = 0;
    Mode mode_ = Mode::Normal;
    bool started_ = false;
};

}  // namespace pdb
