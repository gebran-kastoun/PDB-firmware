#include "uart.hpp"

#include "pdb/board.hpp"
#include "stm32g4xx_hal.h"

namespace pdb::target {

static_assert(kUartTx == Pin{Port::A, 2} && kUartRx == Pin{Port::A, 3}, "update begin()");

Uart& uart() {
    static Uart instance;
    return instance;
}

bool Uart::begin(std::uint32_t baud) {
    RCC_PeriphCLKInitTypeDef clock{};
    clock.PeriphClockSelection = RCC_PERIPHCLK_USART2;
    clock.Usart2ClockSelection = RCC_USART2CLKSOURCE_PCLK1;
    if (HAL_RCCEx_PeriphCLKConfig(&clock) != HAL_OK) return false;
    __HAL_RCC_USART2_CLK_ENABLE();

    GPIO_InitTypeDef pins{};
    pins.Pin = GPIO_PIN_2 | GPIO_PIN_3;
    pins.Mode = GPIO_MODE_AF_PP;
    pins.Pull = GPIO_PULLUP;  // RX must not float when nothing is plugged in
    pins.Speed = GPIO_SPEED_FREQ_LOW;
    pins.Alternate = GPIO_AF7_USART2;
    HAL_GPIO_Init(GPIOA, &pins);

    UART_HandleTypeDef handle{};
    handle.Instance = USART2;
    handle.Init.BaudRate = baud;
    handle.Init.WordLength = UART_WORDLENGTH_8B;
    handle.Init.StopBits = UART_STOPBITS_1;
    handle.Init.Parity = UART_PARITY_NONE;
    handle.Init.Mode = UART_MODE_TX_RX;
    handle.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    handle.Init.OverSampling = UART_OVERSAMPLING_16;
    handle.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
    handle.Init.ClockPrescaler = UART_PRESCALER_DIV1;
    if (HAL_UART_Init(&handle) != HAL_OK) return false;

    HAL_NVIC_SetPriority(USART2_IRQn, 5, 0);
    HAL_NVIC_EnableIRQ(USART2_IRQn);
    SET_BIT(USART2->CR1, USART_CR1_RXNEIE_RXFNEIE);
    return true;
}

bool Uart::write(const char* data, std::size_t length) {
    if (tx_.space() < length) return false;
    for (std::size_t i = 0; i < length; ++i) tx_.push(data[i]);
    // The interrupt also changes CR1, so this read-modify-write must be atomic.
    ATOMIC_SET_BIT(USART2->CR1, USART_CR1_TXEIE_TXFNFIE);
    return true;
}

void Uart::onInterrupt() {
    const std::uint32_t status = USART2->ISR;
    if (status & (USART_ISR_ORE | USART_ISR_NE | USART_ISR_FE)) {
        USART2->ICR = USART_ICR_ORECF | USART_ICR_NECF | USART_ICR_FECF;
        rxErrors_ = rxErrors_ + 1;
    }
    if (status & USART_ISR_RXNE_RXFNE) {
        if (!rx_.push(static_cast<char>(USART2->RDR))) rxErrors_ = rxErrors_ + 1;
    }
    if ((status & USART_ISR_TXE_TXFNF) && (USART2->CR1 & USART_CR1_TXEIE_TXFNFIE)) {
        char next;
        if (tx_.pop(next)) {
            USART2->TDR = static_cast<std::uint8_t>(next);
        } else {
            ATOMIC_CLEAR_BIT(USART2->CR1, USART_CR1_TXEIE_TXFNFIE);
        }
    }
}

}  // namespace pdb::target

extern "C" void USART2_IRQHandler() { pdb::target::uart().onInterrupt(); }
