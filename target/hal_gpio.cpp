#include "hal_gpio.hpp"

#include "stm32g4xx_hal.h"

namespace pdb::target {
namespace {

GPIO_TypeDef* portOf(Pin pin) {
    switch (pin.port) {
        case Port::A: return GPIOA;
        case Port::B: return GPIOB;
        case Port::C: break;
    }
    return GPIOC;
}

std::uint16_t maskOf(Pin pin) { return static_cast<std::uint16_t>(1u << pin.number); }

}  // namespace

HalGpio::HalGpio() {
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
}

void HalGpio::configureOutput(Pin pin, bool initialHigh) {
    write(pin, initialHigh);  // level first, then enable the driver
    GPIO_InitTypeDef init{};
    init.Pin = maskOf(pin);
    init.Mode = GPIO_MODE_OUTPUT_PP;
    init.Pull = GPIO_NOPULL;
    init.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(portOf(pin), &init);
}

void HalGpio::configureInput(Pin pin) {
    GPIO_InitTypeDef init{};
    init.Pin = maskOf(pin);
    init.Mode = GPIO_MODE_INPUT;
    init.Pull = GPIO_NOPULL;  // every status and alert line has an external pull-up
    HAL_GPIO_Init(portOf(pin), &init);
}

void HalGpio::write(Pin pin, bool high) {
    HAL_GPIO_WritePin(portOf(pin), maskOf(pin), high ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

bool HalGpio::read(Pin pin) const {
    return HAL_GPIO_ReadPin(portOf(pin), maskOf(pin)) == GPIO_PIN_SET;
}

}  // namespace pdb::target
