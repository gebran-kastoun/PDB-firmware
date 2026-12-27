// SD card over SPI: start-up, and reading and writing 512-byte blocks.
//
// There is no filesystem yet, so this can't make files a PC can open. See README.md here.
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

class SdCard {
public:
    static constexpr std::size_t kBlockSize = 512;
    enum class Status { Ok, NoCard, Unsupported, Timeout, Rejected, BadCrc };

    explicit SdCard(ISpiCard& spi) : spi_(spi) {}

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
    std::uint32_t address(std::uint32_t block) const { return highCapacity_ ? block : block * 512u; }

    ISpiCard& spi_;
    bool highCapacity_ = false;
};

}  // namespace pdb
