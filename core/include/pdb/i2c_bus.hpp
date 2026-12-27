// I2C interface. mod/i2c supplies the real bus; tests/fakes.hpp has a fake one,
// so mod/ina226 can be tested without hardware or the real driver.
#pragma once
#include <cstddef>
#include <cstdint>

namespace pdb {

class II2cBus {
public:
    // Addresses are 7-bit. All calls return true on success.
    virtual bool write(std::uint8_t address, const std::uint8_t* data, std::size_t length) = 0;
    // Writes txLength bytes, then reads rxLength bytes after a repeated start.
    virtual bool writeRead(std::uint8_t address, const std::uint8_t* tx, std::size_t txLength,
                           std::uint8_t* rx, std::size_t rxLength) = 0;

protected:
    ~II2cBus() = default;
};

}  // namespace pdb
