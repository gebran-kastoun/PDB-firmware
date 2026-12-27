// INA226 current/voltage monitor. Register details: TI SBOS547C, section 7.1.
#pragma once
#include <array>
#include <cstdint>

#include "pdb/board.hpp"
#include "pdb/i2c_bus.hpp"
#include "pdb/limits.hpp"
#include "pdb/telemetry.hpp"

namespace pdb {

class Ina226 {
public:
    enum Register : std::uint8_t {
        kConfig = 0x00,
        kShuntVoltage = 0x01,
        kBusVoltage = 0x02,
        kMaskEnable = 0x06,
        kAlertLimit = 0x07,
        kManufacturerId = 0xFE,
    };
    static constexpr std::uint16_t kManufacturerTi = 0x5449;
    // 16-sample average, 1.1 ms conversions, continuous: a new result every ~35 ms.
    static constexpr std::uint16_t kConfigValue = 0x4527;
    static constexpr std::uint16_t kAlertOnOverCurrent = 0x8000;  // SOL
    static constexpr std::uint16_t kAlertFlag = 0x0010;           // AFF
    static constexpr std::uint16_t kAlertLatch = 0x0001;          // LEN

    // Current is computed here from the shunt voltage (2.5 uV per count), so the chip's
    // calibration register isn't needed and can't be lost in a power dip.
    static constexpr std::int32_t toMilliAmp(std::int16_t raw, std::uint32_t shuntMicroOhm) {
        const std::int32_t scaled = static_cast<std::int32_t>(raw) * 2500;
        const auto half = static_cast<std::int32_t>(shuntMicroOhm / 2);
        return (scaled + (scaled >= 0 ? half : -half)) / static_cast<std::int32_t>(shuntMicroOhm);
    }
    static constexpr std::int32_t toMilliVolt(std::uint16_t raw) {  // 1.25 mV per count
        return (static_cast<std::int32_t>(raw) * 5 + 2) / 4;
    }
    static constexpr std::uint16_t toAlertLimit(std::int32_t milliAmp, std::uint32_t shuntMicroOhm) {
        const std::int64_t raw = static_cast<std::int64_t>(milliAmp) * shuntMicroOhm / 2500;
        return static_cast<std::uint16_t>(raw < 0 ? 0 : raw > 0x7FFF ? 0x7FFF : raw);
    }

    Ina226(II2cBus& bus, const Monitor& monitor) : bus_(bus), monitor_(monitor) {}

    // Checks the chip is there, then configures it and its overcurrent alert.
    bool begin(std::int32_t warnMilliAmp);
    // On failure, reading.valid is false and the old numbers are cleared.
    bool read(MonitorReading& reading);
    // Reads AND clears the latched overcurrent alert.
    bool readAlert(bool& overCurrent);

private:
    bool readRegister(std::uint8_t reg, std::uint16_t& value);
    bool writeRegister(std::uint8_t reg, std::uint16_t value);

    II2cBus& bus_;
    const Monitor& monitor_;
};

// All 10 monitors on the board, in kMonitors order.
class MonitorBank {
public:
    explicit MonitorBank(II2cBus& bus) : bus_(bus) {}

    // Returns a mask of the monitors that are working.
    std::uint16_t begin();
    // Reads every monitor. One that was missing or failed is set up again first,
    // so it recovers by itself.
    void readAll(Snapshot& snapshot);
    bool readAlert(std::size_t index, bool& overCurrent);
    std::uint16_t readyMask() const { return ready_; }

private:
    bool beginOne(std::size_t index);

    II2cBus& bus_;
    std::uint16_t ready_ = 0;
};

}  // namespace pdb
