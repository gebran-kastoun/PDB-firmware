// Builds short text lines in a fixed buffer, without printf or heap memory.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace pdb {

template <std::size_t Size>
class TextBuilder {
public:
    TextBuilder& add(char c) {
        if (length_ < Size) {
            data_[length_++] = c;
        } else {
            overflow_ = true;
        }
        return *this;
    }
    TextBuilder& add(const char* text) {
        while (*text != '\0') add(*text++);
        return *this;
    }
    TextBuilder& addInt(std::int64_t value) {
        if (value < 0) add('-');
        auto rest = value < 0 ? 0 - static_cast<std::uint64_t>(value) : static_cast<std::uint64_t>(value);
        char digits[20];
        int n = 0;
        do {
            digits[n++] = static_cast<char>('0' + rest % 10);
            rest /= 10;
        } while (rest != 0);
        while (n > 0) add(digits[--n]);
        return *this;
    }
    TextBuilder& addHex(std::uint32_t value, int digits) {
        for (int i = digits - 1; i >= 0; --i) add("0123456789ABCDEF"[(value >> (4 * i)) & 0xF]);
        return *this;
    }
    const char* data() const { return data_.data(); }
    std::size_t size() const { return length_; }
    bool overflowed() const { return overflow_; }

private:
    std::array<char, Size> data_{};
    std::size_t length_ = 0;
    bool overflow_ = false;
};

}  // namespace pdb
