// GPIO interface. Real version: target/hal_gpio.*  Fake version: tests/fakes.hpp
#pragma once
#include "pdb/board.hpp"

namespace pdb {

class IGpio {
public:
    // Must set the output level BEFORE enabling the driver, so the pin never glitches.
    virtual void configureOutput(Pin pin, bool initialHigh) = 0;
    virtual void configureInput(Pin pin) = 0;
    virtual void write(Pin pin, bool high) = 0;
    virtual bool read(Pin pin) const = 0;

protected:
    ~IGpio() = default;
};

}  // namespace pdb
