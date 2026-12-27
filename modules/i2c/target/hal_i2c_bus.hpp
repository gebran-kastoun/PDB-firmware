// I2C2 on PA8 (SDA) / PA9 (SCL), shared by all 10 INA226s and header J904.
#pragma once
#include "pdb/i2c_bus.hpp"
#include "stm32g4xx_hal.h"

namespace pdb::target {

class HalI2cBus final : public II2cBus {
public:
    bool begin();  // also frees a stuck bus; call again to recover after errors
    bool probe(std::uint8_t address);  // true if a device answers
    bool write(std::uint8_t address, const std::uint8_t* data, std::size_t length) override;
    bool writeRead(std::uint8_t address, const std::uint8_t* tx, std::size_t txLength,
                   std::uint8_t* rx, std::size_t rxLength) override;

private:
    bool check(HAL_StatusTypeDef status);
    I2C_HandleTypeDef handle_{};
};

}  // namespace pdb::target
