// USART2 on J1003 (pin 1 GND, pin 2 board TX, pin 3 board RX), 3.3 V, 115200 8N1.
// Interrupt-driven both ways, so sending never blocks the main loop.
#pragma once
#include <cstdint>

#include "pdb/ring_buffer.hpp"
#include "pdb/serial.hpp"

namespace pdb::target {

class Uart final : public ISerial {
public:
    bool begin(std::uint32_t baud = 115200);
    bool write(const char* data, std::size_t length) override;
    bool read(char& out) override { return rx_.pop(out); }
    std::uint32_t rxErrors() const { return rxErrors_; }  // overrun, noise, framing, or full buffer

    void onInterrupt();  // called by USART2_IRQHandler only

private:
    RingBuffer<char, 256> rx_;
    RingBuffer<char, 2048> tx_;
    volatile std::uint32_t rxErrors_ = 0;
};

// The one and only UART object, shared with the interrupt handler.
Uart& uart();

}  // namespace pdb::target
