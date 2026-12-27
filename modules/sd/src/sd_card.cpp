#include "pdb/sd_card.hpp"

namespace pdb {

std::uint8_t SdCard::crc7(const std::uint8_t* data, std::size_t length) {
    std::uint8_t crc = 0;
    for (std::size_t i = 0; i < length; ++i) {
        for (int bit = 7; bit >= 0; --bit) {
            const int in = (data[i] >> bit) & 1;
            const int top = (crc >> 6) & 1;
            crc = static_cast<std::uint8_t>((crc << 1) & 0x7F);
            if ((in ^ top) != 0) crc = static_cast<std::uint8_t>(crc ^ 0x09);
        }
    }
    return crc;
}

std::uint16_t SdCard::crc16(const std::uint8_t* data, std::size_t length) {
    std::uint32_t crc = 0;
    for (std::size_t i = 0; i < length; ++i) {
        crc ^= static_cast<std::uint32_t>(data[i]) << 8;
        for (int bit = 0; bit < 8; ++bit) crc = (crc & 0x8000u) ? (crc << 1) ^ 0x1021u : crc << 1;
        crc &= 0xFFFFu;
    }
    return static_cast<std::uint16_t>(crc);
}

bool SdCard::waitReady(std::uint32_t timeoutMs) {
    const std::uint32_t start = spi_.nowMs();
    do {
        if (spi_.transfer(0xFF) == 0xFF) return true;
        runOthers();
    } while (spi_.nowMs() - start < timeoutMs);
    return spi_.transfer(0xFF) == 0xFF;  // in case the time went to runOthers, not the card
}

void SdCard::deselect() {
    spi_.select(false);
    spi_.transfer(0xFF);  // the card needs 8 clocks to let go of the data line
    runOthers();
}

// Leaves the card selected so the caller can read more. 0xFF means no answer.
std::uint8_t SdCard::command(std::uint8_t index, std::uint32_t argument) {
    spi_.select(true);
    if (index != 0 && !waitReady(300)) return 0xFF;
    std::uint8_t frame[6] = {static_cast<std::uint8_t>(0x40 | index),
                             static_cast<std::uint8_t>(argument >> 24),
                             static_cast<std::uint8_t>(argument >> 16),
                             static_cast<std::uint8_t>(argument >> 8),
                             static_cast<std::uint8_t>(argument), 0};
    frame[5] = static_cast<std::uint8_t>((crc7(frame, 5) << 1) | 1);
    for (std::uint8_t b : frame) spi_.transfer(b);
    for (int i = 0; i < 10; ++i) {
        const std::uint8_t r = spi_.transfer(0xFF);
        if ((r & 0x80) == 0) return r;
    }
    return 0xFF;
}

std::uint8_t SdCard::appCommand(std::uint8_t index, std::uint32_t argument) {
    const std::uint8_t r = command(55, 0);
    deselect();
    return r > 1 ? r : command(index, argument);
}

SdCard::Status SdCard::begin() {
    highCapacity_ = false;
    spi_.setFast(false);
    spi_.select(false);
    for (int i = 0; i < 10; ++i) spi_.transfer(0xFF);  // at least 74 clocks to wake up

    bool idle = false;
    for (int i = 0; i < 10 && !idle; ++i) {
        idle = command(0, 0) == 0x01;
        deselect();
    }
    if (!idle) return Status::NoCard;

    const bool version2 = command(8, 0x1AA) == 0x01;
    if (version2) {
        std::uint8_t echo[4];
        for (auto& b : echo) b = spi_.transfer(0xFF);
        if (echo[2] != 0x01 || echo[3] != 0xAA) {
            deselect();
            return Status::Unsupported;
        }
    }
    deselect();

    const std::uint32_t start = spi_.nowMs();
    std::uint8_t r = 0xFF;
    do {
        r = appCommand(41, version2 ? 0x40000000u : 0);
        deselect();
        if (r > 1) return Status::Unsupported;
    } while (r != 0 && spi_.nowMs() - start < 1000);
    if (r != 0) return Status::Timeout;

    if (version2) {
        if (command(58, 0) != 0) {
            deselect();
            return Status::Unsupported;
        }
        highCapacity_ = (spi_.transfer(0xFF) & 0x40) != 0;
        for (int i = 0; i < 3; ++i) spi_.transfer(0xFF);
        deselect();
    }
    if (!highCapacity_) {
        const bool ok = command(16, kBlockSize) == 0;
        deselect();
        if (!ok) return Status::Unsupported;
    }
    const bool crcOn = command(59, 1) == 0;  // make the card check our data too
    deselect();
    if (!crcOn) return Status::Unsupported;
    spi_.setFast(true);
    return Status::Ok;
}

SdCard::Status SdCard::readBlock(std::uint32_t block, std::uint8_t* out) {
    if (command(17, address(block)) != 0) {
        deselect();
        return Status::Rejected;
    }
    const std::uint32_t start = spi_.nowMs();
    std::uint8_t token = spi_.transfer(0xFF);
    while (token == 0xFF && spi_.nowMs() - start < 200) {
        runOthers();
        token = spi_.transfer(0xFF);
    }
    if (token != 0xFE) {
        deselect();
        return token == 0xFF ? Status::Timeout : Status::Rejected;
    }
    for (std::size_t i = 0; i < kBlockSize; ++i) out[i] = spi_.transfer(0xFF);
    const std::uint8_t high = spi_.transfer(0xFF);
    const std::uint8_t low = spi_.transfer(0xFF);
    deselect();
    return crc16(out, kBlockSize) == ((high << 8) | low) ? Status::Ok : Status::BadCrc;
}

SdCard::Status SdCard::writeBlock(std::uint32_t block, const std::uint8_t* data) {
    if (command(24, address(block)) != 0) {
        deselect();
        return Status::Rejected;
    }
    spi_.transfer(0xFF);
    spi_.transfer(0xFE);
    for (std::size_t i = 0; i < kBlockSize; ++i) spi_.transfer(data[i]);
    const std::uint16_t crc = crc16(data, kBlockSize);
    spi_.transfer(static_cast<std::uint8_t>(crc >> 8));
    spi_.transfer(static_cast<std::uint8_t>(crc & 0xFF));
    const std::uint8_t response = spi_.transfer(0xFF) & 0x1F;
    if (response != 0x05) {
        deselect();
        return response == 0x0B ? Status::BadCrc : Status::Rejected;
    }
    const bool done = waitReady(500);
    deselect();
    return done ? Status::Ok : Status::Timeout;
}

}  // namespace pdb
