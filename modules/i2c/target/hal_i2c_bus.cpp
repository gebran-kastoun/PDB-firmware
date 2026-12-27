#include "hal_i2c_bus.hpp"

#include "pdb/board.hpp"
#include "pdb/i2c_recovery.hpp"
#include "pdb/i2c_timing.hpp"

namespace pdb::target {
namespace {

static_assert(kI2cSda == Pin{Port::A, 8} && kI2cScl == Pin{Port::A, 9}, "update the pins below");
constexpr std::uint16_t kSda = GPIO_PIN_8;
constexpr std::uint16_t kScl = GPIO_PIN_9;
constexpr std::uint32_t kTimeoutMs = 5;  // a normal transfer takes under 1 ms

void configurePins(std::uint32_t mode) {
    GPIO_InitTypeDef pins{};
    pins.Pin = kSda | kScl;
    pins.Mode = mode;
    pins.Pull = GPIO_NOPULL;  // R904 / R905 on the board
    pins.Speed = GPIO_SPEED_FREQ_LOW;
    pins.Alternate = GPIO_AF4_I2C2;
    HAL_GPIO_Init(GPIOA, &pins);
}

class GpioLines final : public II2cLines {
public:
    void setScl(bool released) override { write(kScl, released); }
    void setSda(bool released) override { write(kSda, released); }
    bool readScl() const override { return HAL_GPIO_ReadPin(GPIOA, kScl) == GPIO_PIN_SET; }
    bool readSda() const override { return HAL_GPIO_ReadPin(GPIOA, kSda) == GPIO_PIN_SET; }
    void halfBitDelay() override {
        // At least 5 us; each pass is several cycles.
        for (volatile std::uint32_t i = 0; i < SystemCoreClock / 1000000u; i = i + 1) {
        }
    }

private:
    static void write(std::uint16_t pin, bool high) {
        HAL_GPIO_WritePin(GPIOA, pin, high ? GPIO_PIN_SET : GPIO_PIN_RESET);
    }
};

std::uint16_t shifted(std::uint8_t address) { return static_cast<std::uint16_t>(address << 1); }

}  // namespace

bool HalI2cBus::begin() {
    if (handle_.Instance != nullptr) HAL_I2C_DeInit(&handle_);

    HAL_GPIO_WritePin(GPIOA, kSda | kScl, GPIO_PIN_SET);
    configurePins(GPIO_MODE_OUTPUT_OD);
    GpioLines lines;
    if (!recoverI2cBus(lines)) return false;

    // The 16 MHz internal clock keeps I2C timing the same even if the crystal fails.
    RCC_OscInitTypeDef hsi{};
    hsi.OscillatorType = RCC_OSCILLATORTYPE_HSI;
    hsi.HSIState = RCC_HSI_ON;
    hsi.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
    hsi.PLL.PLLState = RCC_PLL_NONE;
    if (HAL_RCC_OscConfig(&hsi) != HAL_OK) return false;
    RCC_PeriphCLKInitTypeDef clock{};
    clock.PeriphClockSelection = RCC_PERIPHCLK_I2C2;
    clock.I2c2ClockSelection = RCC_I2C2CLKSOURCE_HSI;
    if (HAL_RCCEx_PeriphCLKConfig(&clock) != HAL_OK) return false;
    __HAL_RCC_I2C2_CLK_ENABLE();
    __HAL_RCC_I2C2_FORCE_RESET();
    __HAL_RCC_I2C2_RELEASE_RESET();

    configurePins(GPIO_MODE_AF_OD);
    handle_.Instance = I2C2;
    handle_.Init.Timing = kI2c100kHz.reg;
    handle_.Init.OwnAddress1 = 0;
    handle_.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
    handle_.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
    handle_.Init.OwnAddress2 = 0;
    handle_.Init.OwnAddress2Masks = I2C_OA2_NOMASK;
    handle_.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
    handle_.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
    return HAL_I2C_Init(&handle_) == HAL_OK;
}

bool HalI2cBus::probe(std::uint8_t address) {
    return HAL_I2C_IsDeviceReady(&handle_, shifted(address), 2, kTimeoutMs) == HAL_OK;
}

bool HalI2cBus::write(std::uint8_t address, const std::uint8_t* data, std::size_t length) {
    return check(HAL_I2C_Master_Transmit(&handle_, shifted(address), const_cast<std::uint8_t*>(data),
                                         static_cast<std::uint16_t>(length), kTimeoutMs));
}

bool HalI2cBus::writeRead(std::uint8_t address, const std::uint8_t* tx, std::size_t txLength,
                          std::uint8_t* rx, std::size_t rxLength) {
    if (txLength != 1) return false;  // every device here uses 1-byte register addresses
    return check(HAL_I2C_Mem_Read(&handle_, shifted(address), tx[0], I2C_MEMADD_SIZE_8BIT, rx,
                                  static_cast<std::uint16_t>(rxLength), kTimeoutMs));
}

bool HalI2cBus::check(HAL_StatusTypeDef status) {
    if (status == HAL_OK) return true;
    // A missing device just doesn't answer (AF). Anything else may have wedged the bus.
    if ((HAL_I2C_GetError(&handle_) & ~static_cast<std::uint32_t>(HAL_I2C_ERROR_AF)) != 0 ||
        status == HAL_BUSY) {
        begin();
    }
    return false;
}

}  // namespace pdb::target
