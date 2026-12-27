// SD card over SPI: start-up, and reading and writing 512-byte blocks.
//
// To save files a PC can open, use SdLogger instead.
#pragma once
#include <cstddef>
#include <cstdint>

namespace pdb {

class ISpiCard {
public:
    virtual void select(bool selected) = 0;
    virtual std::uint8_t transfer(std::uint8_t out) = 0;
    virtual void setFast(bool fast) = 0;  // slow must be 100-400 kHz
    virtual std::uint32_t nowMs() = 0;

protected:
    ~ISpiCard() = default;
};

// Called over and over while the card is busy, so the rest of the firmware keeps running.
// Must not use the card.
class IWhileWaiting {
public:
    virtual void whileWaiting() = 0;

protected:
    ~IWhileWaiting() = default;
};

class SdCard {
public:
    static constexpr std::size_t kBlockSize = 512;
    enum class Status { Ok, NoCard, Unsupported, Timeout, Rejected, BadCrc };

    explicit SdCard(ISpiCard& spi, IWhileWaiting* other = nullptr) : spi_(spi), other_(other) {}

    Status begin();
    Status readBlock(std::uint32_t block, std::uint8_t* out);
    Status writeBlock(std::uint32_t block, const std::uint8_t* data);

    static std::uint8_t crc7(const std::uint8_t* data, std::size_t length);
    static std::uint16_t crc16(const std::uint8_t* data, std::size_t length);

private:
    std::uint8_t command(std::uint8_t index, std::uint32_t argument);
    std::uint8_t appCommand(std::uint8_t index, std::uint32_t argument);
    bool waitReady(std::uint32_t timeoutMs);
    void deselect();
    void runOthers() {
        if (other_ != nullptr) other_->whileWaiting();
    }
    std::uint32_t address(std::uint32_t block) const { return highCapacity_ ? block : block * 512u; }

    ISpiCard& spi_;
    IWhileWaiting* other_;
    bool highCapacity_ = false;
};

}  // namespace pdb
