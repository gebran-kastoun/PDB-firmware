// Formats a simulated card, logs to it, and reads the files back.
#include <algorithm>
#include <string>
#include <vector>

#include "fake_card.hpp"
#include "pdb/csv_log.hpp"
#include "pdb/sd_logger.hpp"
#include "test.hpp"

#include "fatfs_port.hpp"  // last, see the note in it

using namespace pdb;
using State = SdLogger::State;

namespace {
void format(fake::FakeCard& spi, std::uint32_t sectors, BYTE type) {
    static BYTE work[4096];
    static FATFS fs;
    SdCard card(spi);
    fatfs::useCard(&card);
    fatfs::testCardSectors = sectors;
    const MKFS_PARM options{type, 0, 0, 0, type == FM_FAT32 ? 512u : 0u};
    CHECK_EQ(f_mkfs("", &options, work, sizeof work), FR_OK);
    f_mount(nullptr, "", 0);
    (void)fs;
}
// Reads with a new mount, like putting the card in another machine.
std::string readFile(fake::FakeCard& spi, const char* name) {
    static FATFS fs;
    static FIL f;
    SdCard card(spi);
    fatfs::useCard(&card);
    std::string text;
    if (f_mount(&fs, "", 1) == FR_OK && f_open(&f, name, FA_READ) == FR_OK) {
        char buffer[512];
        UINT n = 0;
        while (f_read(&f, buffer, sizeof buffer, &n) == FR_OK && n > 0) text.append(buffer, n);
    } else {
        text = "missing";
    }
    f_mount(nullptr, "", 0);
    return text;
}
// The rest of the firmware: takes readings, and notes the longest time it had to wait.
struct Firmware final : IWhileWaiting {
    explicit Firmware(fake::FakeCard& c) : card(c), lastRunMs(c.nowMs()) {}
    void whileWaiting() override {
        const std::uint32_t now = card.nowMs();
        if (now - lastRunMs > longestPauseMs) longestPauseMs = now - lastRunMs;
        lastRunMs = now;
        snapshot.uptimeMs = now;
        if (log != nullptr) log->log(now, snapshot);
    }
    void run(SdLogger& logger, std::uint32_t ms) {
        log = &logger;
        const std::uint32_t start = card.nowMs();
        while (card.nowMs() - start < ms) {
            card.advanceUs(500);
            whileWaiting();
            logger.service(card.nowMs());
        }
    }
    fake::FakeCard& card;
    SdLogger* log = nullptr;
    Snapshot snapshot;
    std::uint32_t lastRunMs, longestPauseMs = 0;
};
std::vector<std::uint32_t> rowTimes(const std::string& text) {
    std::vector<std::uint32_t> times;
    for (std::size_t at = text.find('\n'); at != std::string::npos && at + 1 < text.size();
         at = text.find('\n', at + 1)) {
        times.push_back(static_cast<std::uint32_t>(std::stoul(text.substr(at + 1, 10))));
    }
    return times;
}
std::uint32_t largestGap(const std::vector<std::uint32_t>& times) {
    std::uint32_t gap = 0;
    for (std::size_t i = 1; i < times.size(); ++i) gap = std::max(gap, times[i] - times[i - 1]);
    return gap;
}
std::string header() {
    const CsvLine h = csvHeader();
    return {h.data(), h.size()};
}
Snapshot sample() {
    Snapshot s;
    for (std::size_t i = 0; i < s.monitors.size(); ++i) s.monitors[i] = {true, 5200, 100};
    return s;
}
}  // namespace

TEST(logs_readable_csv_on_fat32) {
    fake::FakeCard spi;
    format(spi, 131072, FM_FAT32);  // 64 MB
    Firmware fw(spi);
    fw.snapshot = sample();
    SdLogger log(spi, fw);
    fw.run(log, 10010);
    CHECK(log.state() == State::Logging);
    // No clean shutdown here: this is what survives pulling the power.
    const std::string text = readFile(spi, "LOG00001.CSV");
    CHECK(text.rfind(header(), 0) == 0);
    CHECK(text.substr(text.size() - 2) == "\r\n");
    const auto times = rowTimes(text);
    CHECK(times.size() >= 85 && times.size() <= 101);
    CHECK(largestGap(times) <= 105);
}
TEST(very_slow_card_never_holds_up_the_firmware_or_loses_rows) {
    fake::FakeCard spi;
    format(spi, 131072, FM_FAT32);
    spi.busyMs = 400;
    Firmware fw(spi);
    fw.snapshot = sample();
    SdLogger log(spi, fw);
    fw.run(log, 60000);
    CHECK(log.state() == State::Logging);
    CHECK(fw.longestPauseMs <= 2);
    CHECK_EQ(log.droppedRows(), 0u);
    spi.busyMs = 0;
    const auto times = rowTimes(readFile(spi, "LOG00001.CSV"));
    CHECK(times.size() > 540);
    CHECK(largestGap(times) <= 105);
}
TEST(card_that_never_finishes_is_given_up_without_a_pause) {
    fake::FakeCard spi;
    format(spi, 16384, FM_FAT);
    Firmware fw(spi);
    fw.snapshot = sample();
    SdLogger log(spi, fw);
    fw.run(log, 3000);
    spi.stuckBusy = true;
    fw.run(log, 20000);
    CHECK(log.state() != State::Logging);
    CHECK(fw.longestPauseMs <= 5);
}
TEST(every_start_makes_a_new_file_and_keeps_the_old_ones) {
    fake::FakeCard spi;
    format(spi, 16384, FM_FAT);
    for (std::uint32_t boot = 1; boot <= 3; ++boot) {
        Firmware fw(spi);
        fw.snapshot = sample();
        fw.snapshot.monitors[0].milliVolt = static_cast<std::int32_t>(boot);
        SdLogger log(spi, fw);
        fw.run(log, 2500);
        CHECK_EQ(log.fileNumber(), boot);
    }
    CHECK(readFile(spi, "LOG00001.CSV").find(",1,100,") != std::string::npos);
    CHECK(readFile(spi, "LOG00003.CSV").find(",3,100,") != std::string::npos);
}
TEST(unformatted_card_is_never_written) {
    fake::FakeCard spi;
    Firmware fw(spi);
    SdLogger log(spi, fw);
    fw.run(log, 20000);
    CHECK(log.state() == State::NotFat);
    CHECK(spi.blocks.empty());
}
TEST(survives_removal_and_reinsertion) {
    fake::FakeCard spi;
    format(spi, 16384, FM_FAT);
    Firmware fw(spi);
    fw.snapshot = sample();
    SdLogger log(spi, fw);
    spi.present = false;
    fw.run(log, 1000);
    CHECK(log.state() == State::NoCard);
    spi.present = true;
    fw.run(log, 7000);
    CHECK(log.state() == State::Logging);
    spi.present = false;
    fw.run(log, 2000);
    CHECK(log.state() != State::Logging);
    spi.present = true;
    fw.run(log, 10000);
    CHECK(log.state() == State::Logging);
    CHECK_EQ(log.fileNumber(), 2u);
    CHECK(fw.longestPauseMs <= 5);
    CHECK(rowTimes(readFile(spi, "LOG00001.CSV")).size() >= 10);
    // Rows from while the card was out aren't replayed into the new file.
    CHECK(largestGap(rowTimes(readFile(spi, "LOG00002.CSV"))) <= 105);
}
TEST(full_card_stops_cleanly) {
    fake::FakeCard spi;
    format(spi, 256, FM_FAT);  // 128 KB
    Firmware fw(spi);
    fw.snapshot = sample();
    SdLogger log(spi, fw);
    fw.run(log, 200000);
    CHECK(log.state() == State::Full);
    CHECK_EQ(log.fileNumber(), 1u);
    CHECK(readFile(spi, "LOG00001.CSV").size() > 50000);
    CHECK(readFile(spi, "LOG00002.CSV") == "missing");
}
