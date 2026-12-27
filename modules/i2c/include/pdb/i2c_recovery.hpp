// Frees an I2C bus where a device is holding SDA low, e.g. after the MCU reset mid-read.
#pragma once

namespace pdb {

class II2cLines {
public:
    // true releases the line (the pull-up takes it high), false pulls it low.
    virtual void setScl(bool released) = 0;
    virtual void setSda(bool released) = 0;
    virtual bool readScl() const = 0;
    virtual bool readSda() const = 0;
    virtual void halfBitDelay() = 0;

protected:
    ~II2cLines() = default;
};

// Clocks out up to 9 bits until SDA is released, then sends a STOP.
// Returns true if both lines end up high. False means a short, missing pull-ups or a dead device.
inline bool recoverI2cBus(II2cLines& lines) {
    lines.setSda(true);
    lines.setScl(true);
    lines.halfBitDelay();
    for (int i = 0; i < 9 && !lines.readSda(); ++i) {
        lines.setScl(false);
        lines.halfBitDelay();
        lines.setScl(true);
        lines.halfBitDelay();
    }
    // STOP: SDA rises while SCL is high.
    lines.setScl(false);
    lines.halfBitDelay();
    lines.setSda(false);
    lines.halfBitDelay();
    lines.setScl(true);
    lines.halfBitDelay();
    lines.setSda(true);
    lines.halfBitDelay();
    return lines.readScl() && lines.readSda();
}

}  // namespace pdb
