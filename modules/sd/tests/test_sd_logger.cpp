// Formats a simulated card, logs to it, and reads the files back.
#include <algorithm>
#include <string>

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
void run(SdLogger& log, Snapshot& s, std::uint32_t from, std::uint32_t to) {
    for (std::uint32_t t = from; t < to; t += 10) {
        s.uptimeMs = t;
        log.update(t, s);
    }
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
    Snapshot s = sample();
    SdLogger log(spi);
    run(log, s, 0, 10010);
    CHECK(log.state() == State::Logging);
    // No clean shutdown here: this is what survives pulling the power.
    const std::string text = readFile(spi, "LOG00001.CSV");
    CHECK(text.rfind(header() + "100,", 0) == 0);
    CHECK(text.substr(text.size() - 2) == "\r\n");
    const auto rows = std::count(text.begin(), text.end(), '\n') - 1;
    CHECK(rows >= 90 && rows <= 101);
    CHECK(text.find("\n5000,") != std::string::npos);
}
TEST(every_start_makes_a_new_file_and_keeps_the_old_ones) {
    fake::FakeCard spi;
    format(spi, 16384, FM_FAT);
    Snapshot s = sample();
    for (std::uint32_t boot = 1; boot <= 3; ++boot) {
        SdLogger log(spi);
        s.monitors[0].milliVolt = static_cast<std::int32_t>(boot);
        run(log, s, 0, 2010);
        CHECK_EQ(log.fileNumber(), boot);
    }
    CHECK(readFile(spi, "LOG00001.CSV").find(",1,100,") != std::string::npos);
    CHECK(readFile(spi, "LOG00003.CSV").find(",3,100,") != std::string::npos);
}
TEST(unformatted_card_is_never_written) {
    fake::FakeCard spi;
    Snapshot s = sample();
    SdLogger log(spi);
    run(log, s, 0, 20000);
    CHECK(log.state() == State::NotFat);
    CHECK(spi.blocks.empty());
}
TEST(survives_removal_and_reinsertion) {
    fake::FakeCard spi;
    format(spi, 16384, FM_FAT);
    Snapshot s = sample();
    SdLogger log(spi);
    spi.present = false;
    run(log, s, 0, 1000);
    CHECK(log.state() == State::NoCard);
    spi.present = true;
    run(log, s, 1000, 8000);
    CHECK(log.state() == State::Logging);
    spi.present = false;
    run(log, s, 8000, 10000);
    CHECK(log.state() != State::Logging);
    spi.present = true;
    run(log, s, 10000, 20000);
    CHECK(log.state() == State::Logging);
    CHECK_EQ(log.fileNumber(), 2u);
    CHECK(readFile(spi, "LOG00001.CSV").find("\n6000,") != std::string::npos);
}
TEST(full_card_stops_cleanly) {
    fake::FakeCard spi;
    format(spi, 256, FM_FAT);  // 128 KB
    Snapshot s = sample();
    SdLogger log(spi);
    run(log, s, 0, 400000);
    CHECK(log.state() == State::Full);
    CHECK_EQ(log.fileNumber(), 1u);
    CHECK(readFile(spi, "LOG00001.CSV").size() > 50000);
    CHECK(readFile(spi, "LOG00002.CSV") == "missing");
}
