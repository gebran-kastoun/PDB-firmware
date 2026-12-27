#pragma once
#include "pdb/gpio.hpp"

namespace pdb::target {

class HalGpio final : public IGpio {
public:
    HalGpio();  // enables the GPIO clocks
    void configureOutput(Pin pin, bool initialHigh) override;
    void configureInput(Pin pin) override;
    void write(Pin pin, bool high) override;
    bool read(Pin pin) const override;
};

}  // namespace pdb::target
