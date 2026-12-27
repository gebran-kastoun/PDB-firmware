#include "hal_spi_card.hpp"

#include "stm32g4xx_hal.h"

namespace pdb::target {
namespace {

static_assert(kSdSck == Pin{Port::B, 13} && kSdMiso == Pin{Port::B, 14} && kSdMosi == Pin{Port::B, 15},
              "update the SPI pins below");

void slowHalfClock() {  // at least 1.25 us, for 400 kHz or less
    for (volatile std::uint32_t i = 0; i < SystemCoreClock / 2000000u; i = i + 1) {
    }
}

}  // namespace

HalSpiCard::HalSpiCard(IGpio& gpio) : gpio_(gpio) {
    gpio_.configureOutput(kSdCs, true);
    gpio_.configureInput(kSdCardDetect);
    setFast(false);
}

// Card start-up must run at 400 kHz or less, but SPI2 can't go below 664 kHz with a
// 170 MHz bus clock. So start-up toggles the pins in software, then SPI2 takes over.
void HalSpiCard::setFast(bool fast) {
    fast_ = fast;
    if (!fast) {
        gpio_.configureOutput(kSdSck, false);
        gpio_.configureOutput(kSdMosi, true);
        gpio_.configureInput(kSdMiso);
        return;
    }
    __HAL_RCC_SPI2_CLK_ENABLE();
    SPI2->CR1 = 0;
    SPI2->CR2 = (7u << SPI_CR2_DS_Pos) | SPI_CR2_FRXTH;                       // 8-bit
    SPI2->CR1 = SPI_CR1_MSTR | SPI_CR1_SSM | SPI_CR1_SSI | (3u << SPI_CR1_BR_Pos);  // /16 = 10.6 MHz
    SPI2->CR1 |= SPI_CR1_SPE;
    GPIO_InitTypeDef pins{};
    pins.Pin = GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15;
    pins.Mode = GPIO_MODE_AF_PP;
    pins.Pull = GPIO_NOPULL;
    pins.Speed = GPIO_SPEED_FREQ_MEDIUM;
    pins.Alternate = GPIO_AF5_SPI2;
    HAL_GPIO_Init(GPIOB, &pins);
}

void HalSpiCard::select(bool selected) { gpio_.write(kSdCs, !selected); }

std::uint8_t HalSpiCard::transferSlow(std::uint8_t out) {
    std::uint8_t in = 0;
    for (int bit = 7; bit >= 0; --bit) {
        gpio_.write(kSdMosi, ((out >> bit) & 1) != 0);
        slowHalfClock();
        gpio_.write(kSdSck, true);
        in = static_cast<std::uint8_t>((in << 1) | (gpio_.read(kSdMiso) ? 1 : 0));
        slowHalfClock();
        gpio_.write(kSdSck, false);
    }
    gpio_.write(kSdMosi, true);
    return in;
}

std::uint8_t HalSpiCard::transfer(std::uint8_t out) {
    if (!fast_) return transferSlow(out);
    *reinterpret_cast<volatile std::uint8_t*>(&SPI2->DR) = out;
    while ((SPI2->SR & SPI_SR_RXNE) == 0) {
    }
    return *reinterpret_cast<volatile std::uint8_t*>(&SPI2->DR);
}

std::uint32_t HalSpiCard::nowMs() { return HAL_GetTick(); }

}  // namespace pdb::target
