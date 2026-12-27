// SPI2 on PB13-PB15, chip select PB12, card detect PC6 (J902).
#pragma once
#include "pdb/gpio.hpp"
#include "pdb/sd_card.hpp"

namespace pdb::target {

class HalSpiCard final : public ISpiCard {
public:
    explicit HalSpiCard(IGpio& gpio);
    void select(bool selected) override;
    std::uint8_t transfer(std::uint8_t out) override;
    void setFast(bool fast) override;
    std::uint32_t nowMs() override;

private:
    std::uint8_t transferSlow(std::uint8_t out);
    IGpio& gpio_;
    bool fast_ = false;
};

}  // namespace pdb::target
