#include "pdb/ina226.hpp"

namespace pdb {

bool Ina226::readRegister(std::uint8_t reg, std::uint16_t& value) {
    std::uint8_t rx[2] = {};
    if (!bus_.writeRead(monitor_.address, &reg, 1, rx, 2)) return false;
    value = static_cast<std::uint16_t>((rx[0] << 8) | rx[1]);
    return true;
}

bool Ina226::writeRegister(std::uint8_t reg, std::uint16_t value) {
    const std::uint8_t tx[3] = {reg, static_cast<std::uint8_t>(value >> 8),
                                static_cast<std::uint8_t>(value & 0xFF)};
    return bus_.write(monitor_.address, tx, sizeof tx);
}

bool Ina226::begin(std::int32_t warnMilliAmp) {
    std::uint16_t id = 0;
    if (!readRegister(kManufacturerId, id) || id != kManufacturerTi) return false;
    return writeRegister(kConfig, kConfigValue) &&
           writeRegister(kAlertLimit, toAlertLimit(warnMilliAmp, monitor_.shuntMicroOhm)) &&
           writeRegister(kMaskEnable, kAlertOnOverCurrent | kAlertLatch);
}

bool Ina226::read(MonitorReading& reading) {
    std::uint16_t shunt = 0;
    std::uint16_t bus = 0;
    reading = {};
    if (!readRegister(kShuntVoltage, shunt) || !readRegister(kBusVoltage, bus)) return false;
    reading.milliAmp = toMilliAmp(static_cast<std::int16_t>(shunt), monitor_.shuntMicroOhm);
    reading.milliVolt = toMilliVolt(bus);
    reading.valid = true;
    return true;
}

bool Ina226::readAlert(bool& overCurrent) {
    std::uint16_t flags = 0;
    if (!readRegister(kMaskEnable, flags)) return false;
    overCurrent = (flags & kAlertFlag) != 0;
    return true;
}

bool MonitorBank::beginOne(std::size_t index) {
    const auto bit = static_cast<std::uint16_t>(1u << index);
    const bool ok = Ina226(bus_, kMonitors[index]).begin(kWarnMilliAmp[index]);
    ready_ = static_cast<std::uint16_t>(ok ? (ready_ | bit) : (ready_ & ~bit));
    return ok;
}

std::uint16_t MonitorBank::begin() {
    for (std::size_t i = 0; i < kMonitors.size(); ++i) beginOne(i);
    return ready_;
}

void MonitorBank::readAll(Snapshot& snapshot) {
    for (std::size_t i = 0; i < kMonitors.size(); ++i) {
        const auto bit = static_cast<std::uint16_t>(1u << i);
        snapshot.monitors[i] = {};
        if ((ready_ & bit) == 0) {
            beginOne(i);  // its first conversion isn't done yet; read it next time
            continue;
        }
        if (!Ina226(bus_, kMonitors[i]).read(snapshot.monitors[i])) {
            ready_ = static_cast<std::uint16_t>(ready_ & ~bit);
        }
    }
}

bool MonitorBank::readAlert(std::size_t index, bool& overCurrent) {
    if (index >= kMonitors.size()) return false;
    return Ina226(bus_, kMonitors[index]).readAlert(overCurrent);
}

}  // namespace pdb
