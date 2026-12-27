// Turns the 7 ALERT lines into one overcurrent warning per monitor.
//
// Several monitors share a line (CH1+CH3, CH2+CH4, both CH5 ones), so when a line
// goes low, every monitor on it is asked over I2C whether it was the one.
//
// Warn only: this takes a const IGpio, so it cannot switch a channel off.
#pragma once
#include "pdb/gpio.hpp"

namespace pdb {

class IAlertSource {
public:
    // Reads and clears one monitor's alert flag. Index is into kMonitors.
    // Returns false if the monitor could not be read.
    virtual bool readAlert(std::size_t monitor, bool& overCurrent) = 0;

protected:
    ~IAlertSource() = default;
};

class AlertWatcher {
public:
    AlertWatcher(const IGpio& gpio, IAlertSource& source) : gpio_(gpio), source_(source) {}

    // Call every loop or so. The INA226 holds its line low until it is read, so nothing is missed.
    void update() {
        for (Pin line : kAlertLines) {
            if (gpio_.read(line)) continue;
            bool explained = false;
            for (std::size_t i = 0; i < kMonitors.size(); ++i) {
                if (!(kMonitors[i].alert == line)) continue;
                bool over = false;
                if (source_.readAlert(i, over) && over) {
                    warnings_ = static_cast<std::uint16_t>(warnings_ | (1u << i));
                    explained = true;
                }
            }
            if (!explained) ++unexplained_;
        }
    }
    // Bit n = kMonitors[n] has gone over its limit since the last clear().
    std::uint16_t warnings() const { return warnings_; }
    // If the current is still too high, the warning comes back on the next conversion.
    void clear() { warnings_ = 0; }
    // Line was low but no monitor owned up: bad I2C, a shorted line, or a missing pull-up.
    std::uint32_t unexplained() const { return unexplained_; }

private:
    const IGpio& gpio_;
    IAlertSource& source_;
    std::uint16_t warnings_ = 0;
    std::uint32_t unexplained_ = 0;
};

}  // namespace pdb
