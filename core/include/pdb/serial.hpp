// Byte stream interface. mod/uart supplies the real one.
#pragma once
#include <cstddef>

namespace pdb {

class ISerial {
public:
    // Queues the whole message, or drops it and returns false if there is no room.
    virtual bool write(const char* data, std::size_t length) = 0;
    // Gets one received byte. Returns false if there is none.
    virtual bool read(char& out) = 0;

protected:
    ~ISerial() = default;
};

}  // namespace pdb
