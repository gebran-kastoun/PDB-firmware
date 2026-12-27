#include "pdb/sd_logger.hpp"

#include "pdb/csv_log.hpp"

#include "fatfs_port.hpp"

namespace pdb {
namespace {

FATFS volume;
FIL file;

constexpr std::uint32_t kMaxFileNumber = 99999;

SdLogger::State explain(FRESULT result) {
    switch (result) {
        case FR_OK: return SdLogger::State::Logging;
        case FR_NO_FILESYSTEM: return SdLogger::State::NotFat;
        case FR_DENIED: return SdLogger::State::Full;  // no room for another file
        case FR_NOT_READY:
            return fatfs::lastStatus() == SdCard::Status::NoCard ? SdLogger::State::NoCard
                                                                 : SdLogger::State::Error;
        default: return SdLogger::State::Error;
    }
}

// The number in "LOG00042.CSV", or 0 if the name isn't one of ours.
std::uint32_t logNumber(const char* name) {
    if (name[0] != 'L' || name[1] != 'O' || name[2] != 'G') return 0;
    std::uint32_t number = 0;
    for (int i = 3; i < 8; ++i) {
        if (name[i] < '0' || name[i] > '9') return 0;
        number = number * 10 + static_cast<std::uint32_t>(name[i] - '0');
    }
    return name[8] == '.' ? number : 0;
}

FRESULT findHighestLog(std::uint32_t& highest) {
    DIR directory;
    FILINFO info;
    FRESULT result = f_opendir(&directory, "/");
    while (result == FR_OK) {
        result = f_readdir(&directory, &info);
        if (result != FR_OK || info.fname[0] == '\0') break;
        const std::uint32_t number = logNumber(info.fname);
        if (number > highest) highest = number;
    }
    return result;
}

}  // namespace

SdLogger::State SdLogger::openNextFile() {
    fatfs::useCard(&card_);
    FRESULT result = f_mount(&volume, "", 1);
    std::uint32_t highest = 0;
    if (result == FR_OK) result = findHighestLog(highest);
    if (result != FR_OK) return explain(result);
    if (highest >= kMaxFileNumber) return State::Full;

    char name[] = "LOG00000.CSV";
    std::uint32_t rest = highest + 1;
    for (int i = 7; i >= 3; --i, rest /= 10) name[i] = static_cast<char>('0' + rest % 10);
    // CREATE_NEW fails instead of overwriting if the file somehow exists.
    result = f_open(&file, name, FA_WRITE | FA_CREATE_NEW);
    if (result != FR_OK) return explain(result);
    fileNumber_ = highest + 1;

    const CsvLine header = csvHeader();
    const State state = append(header.data(), header.size());
    return state == State::Logging ? explain(f_sync(&file)) : state;
}

SdLogger::State SdLogger::append(const char* text, std::size_t length) {
    UINT written = 0;
    const FRESULT result = f_write(&file, text, static_cast<UINT>(length), &written);
    if (result != FR_OK) return explain(result);
    return written == length ? State::Logging : State::Full;
}

void SdLogger::stop(State why) {
    if (why == State::Full && fileNumber_ != 0) f_close(&file);  // keep everything that fitted
    f_mount(nullptr, "", 0);
    state_ = why;
}

void SdLogger::log(std::uint32_t nowMs, const Snapshot& snapshot) {
    if (state_ != State::Logging && !opening_) return;
    if (nowMs - lastRowMs_ < kRowPeriodMs) return;
    lastRowMs_ = nowMs;
    if (rowCount_ == kBufferRows) {
        ++droppedRows_;
        return;
    }
    rows_[(firstRow_ + rowCount_) % kBufferRows] = snapshot;
    ++rowCount_;
}

SdLogger::State SdLogger::writeBufferedRows() {
    // Only what is here now: log() can add more rows while this waits for the card.
    for (std::size_t left = rowCount_; left > 0; --left) {
        const CsvLine row = csvRow(rows_[firstRow_]);
        firstRow_ = (firstRow_ + 1) % kBufferRows;
        --rowCount_;
        const State result = append(row.data(), row.size());
        if (result != State::Logging) return result;
    }
    return State::Logging;
}

void SdLogger::service(std::uint32_t nowMs) {
    if (state_ == State::Full) return;
    if (state_ != State::Logging) {
        if (state_ != State::Starting && nowMs - lastTryMs_ < kRetryMs) return;
        lastTryMs_ = lastRowMs_ = lastSaveMs_ = nowMs;
        fileNumber_ = 0;
        firstRow_ = rowCount_ = 0;
        opening_ = true;  // keep rows that arrive while the card starts
        const State result = openNextFile();
        opening_ = false;
        state_ = result;
        if (result != State::Logging) stop(result);
        return;
    }
    State result = writeBufferedRows();
    if (result == State::Logging && nowMs - lastSaveMs_ >= kSavePeriodMs) {
        lastSaveMs_ = nowMs;
        result = explain(f_sync(&file));
    }
    if (result != State::Logging) stop(result);
}

}  // namespace pdb
