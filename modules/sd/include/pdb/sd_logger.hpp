// Logs snapshots to CSV files on a FAT32 card: LOG00001.CSV, LOG00002.CSV, ...
//
// Every start makes a new file and never touches existing ones. It never formats a card.
// Rows are saved to the card once a second, so pulling the power loses about 1 s of data.
//
// Doesn't hold up the rest of the firmware: log() only puts a row in a RAM buffer, and
// service() runs IWhileWaiting whenever the card is busy. The longest pause is one
// 512-byte block, roughly 1 ms.
//
// Use only one SdLogger: FatFs keeps its state in globals.
#pragma once
#include <array>
#include <cstdint>

#include "pdb/sd_card.hpp"
#include "pdb/telemetry.hpp"

namespace pdb {

class SdLogger {
public:
    enum class State {
        Starting,
        Logging,
        NoCard,       // retried every 5 s, like the two below
        NotFat,       // needs formatting as FAT32 on a PC
        Error,
        Full,         // stops until restart
    };
    static constexpr std::uint32_t kRowPeriodMs = 100;
    static constexpr std::uint32_t kSavePeriodMs = 1000;
    static constexpr std::uint32_t kRetryMs = 5000;
    static constexpr std::size_t kBufferRows = 128;  // 12.8 s of rows

    SdLogger(ISpiCard& spi, IWhileWaiting& other) : card_(spi, &other) {}
    SdLogger(const SdLogger&) = delete;
    SdLogger& operator=(const SdLogger&) = delete;

    // Call every loop, and from whileWaiting(). Never touches the card.
    void log(std::uint32_t nowMs, const Snapshot& snapshot);

    // Call every loop, but never from whileWaiting().
    void service(std::uint32_t nowMs);

    State state() const { return state_; }
    std::uint32_t fileNumber() const { return fileNumber_; }  // 0 = none yet
    std::uint32_t droppedRows() const { return droppedRows_; }  // card too slow for too long

private:
    State openNextFile();
    State append(const char* text, std::size_t length);
    void stop(State why);
    State writeBufferedRows();

    SdCard card_;
    State state_ = State::Starting;
    bool opening_ = false;
    std::array<Snapshot, kBufferRows> rows_{};
    std::size_t firstRow_ = 0;
    std::size_t rowCount_ = 0;
    std::uint32_t droppedRows_ = 0;
    std::uint32_t fileNumber_ = 0;
    std::uint32_t lastTryMs_ = 0;
    std::uint32_t lastRowMs_ = 0;
    std::uint32_t lastSaveMs_ = 0;
};

}  // namespace pdb
