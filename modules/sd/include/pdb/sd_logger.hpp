// Logs snapshots to CSV files on a FAT32 card: LOG00001.CSV, LOG00002.CSV, ...
//
// Every start makes a new file and never touches existing ones. It never formats a card.
// Rows are saved to the card once a second, so pulling the power loses about 1 s of data.
//
// Use only one SdLogger: FatFs keeps its state in globals.
#pragma once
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

    explicit SdLogger(ISpiCard& spi) : card_(spi) {}
    SdLogger(const SdLogger&) = delete;
    SdLogger& operator=(const SdLogger&) = delete;

    // Call every loop. Usually quick, but a slow card can hold it up for up to about 0.5 s
    // while saving, and starting a bad card can take about 1 s.
    void update(std::uint32_t nowMs, const Snapshot& snapshot);

    State state() const { return state_; }
    std::uint32_t fileNumber() const { return fileNumber_; }  // 0 = none yet

private:
    State openNextFile();
    State append(const char* text, std::size_t length);
    void stop(State why);

    SdCard card_;
    State state_ = State::Starting;
    std::uint32_t fileNumber_ = 0;
    std::uint32_t lastTryMs_ = 0;
    std::uint32_t lastRowMs_ = 0;
    std::uint32_t lastSaveMs_ = 0;
};

}  // namespace pdb
