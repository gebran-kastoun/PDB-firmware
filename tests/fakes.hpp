// Fake hardware for PC unit tests.
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "pdb/gpio.hpp"
#include "pdb/i2c_bus.hpp"
#include "pdb/serial.hpp"

namespace fake {

class Gpio final : public pdb::IGpio {
public:
    enum class Mode { Unset, Input, Output };
    struct State {
        Mode mode = Mode::Unset;
        bool level = false;
        bool everDrivenHigh = false;
    };

    void configureOutput(pdb::Pin pin, bool initialHigh) override {
        at(pin).mode = Mode::Output;
        order.push_back(pin);
        write(pin, initialHigh);
    }
    void configureInput(pdb::Pin pin) override {
        at(pin).mode = Mode::Input;
        order.push_back(pin);
    }
    void write(pdb::Pin pin, bool high) override {
        State& s = at(pin);
        s.level = high;
        s.everDrivenHigh = s.everDrivenHigh || (high && s.mode == Mode::Output);
    }
    bool read(pdb::Pin pin) const override { return pins_[index(pin)].level; }

    State& at(pdb::Pin pin) { return pins_[index(pin)]; }
    void setInput(pdb::Pin pin, bool high) { at(pin).level = high; }

    std::vector<pdb::Pin> order;  // pins in the order they were configured

private:
    static std::size_t index(pdb::Pin pin) {
        return static_cast<std::size_t>(pin.port) * 16u + pin.number;
    }
    std::array<State, 48> pins_{};
};

// Devices with 8-bit register pointers and 16-bit big-endian registers (INA226 style).
class I2cBus final : public pdb::II2cBus {
public:
    std::map<std::uint8_t, std::map<std::uint8_t, std::uint16_t>> devices;
    bool failAll = false;  // simulates a stuck bus

    bool write(std::uint8_t address, const std::uint8_t* data, std::size_t length) override {
        const auto device = devices.find(address);
        if (failAll || device == devices.end()) return false;
        if (length == 3) {
            device->second[data[0]] = static_cast<std::uint16_t>((data[1] << 8) | data[2]);
        }
        return true;
    }
    bool writeRead(std::uint8_t address, const std::uint8_t* tx, std::size_t txLength,
                   std::uint8_t* rx, std::size_t rxLength) override {
        const auto device = devices.find(address);
        if (failAll || device == devices.end() || txLength != 1 || rxLength != 2) return false;
        const std::uint16_t value = device->second[tx[0]];
        rx[0] = static_cast<std::uint8_t>(value >> 8);
        rx[1] = static_cast<std::uint8_t>(value & 0xFF);
        return true;
    }
};

class Serial final : public pdb::ISerial {
public:
    std::string sent;
    std::string incoming;

    bool write(const char* data, std::size_t length) override {
        sent.append(data, length);
        return true;
    }
    bool read(char& out) override {
        if (incoming.empty()) return false;
        out = incoming.front();
        incoming.erase(0, 1);
        return true;
    }
};

}  // namespace fake
