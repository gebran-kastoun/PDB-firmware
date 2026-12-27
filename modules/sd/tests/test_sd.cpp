#include <algorithm>
#include <string>
#include <vector>

#include "fake_card.hpp"
#include "pdb/csv_log.hpp"
#include "pdb/sd_card.hpp"
#include "test.hpp"

using namespace pdb;

using fake::FakeCard;

TEST(crc_matches_published_values) {
    const std::uint8_t cmd0[5] = {0x40, 0, 0, 0, 0};
    const std::uint8_t cmd8[5] = {0x48, 0, 0, 0x01, 0xAA};
    CHECK_EQ((SdCard::crc7(cmd0, 5) << 1) | 1, 0x95);
    CHECK_EQ((SdCard::crc7(cmd8, 5) << 1) | 1, 0x87);
    const std::vector<std::uint8_t> ones(512, 0xFF);
    CHECK_EQ(SdCard::crc16(ones.data(), 512), 0x7FA1);
}
TEST(starts_and_round_trips_both_card_types) {
    for (bool highCapacity : {true, false}) {
        FakeCard spi;
        spi.highCapacity = highCapacity;
        SdCard card(spi);
        CHECK(card.begin() == SdCard::Status::Ok);
        CHECK(spi.fast);
        std::uint8_t out[512], in[512];
        for (int i = 0; i < 512; ++i) out[i] = static_cast<std::uint8_t>(i * 7);
        CHECK(card.writeBlock(1234, out) == SdCard::Status::Ok);
        CHECK(spi.blocks.count(1234) == 1);
        CHECK(card.readBlock(1234, in) == SdCard::Status::Ok);
        CHECK(std::equal(out, out + 512, in));
    }
}
TEST(failures_are_reported_not_hung) {
    FakeCard missing;
    missing.present = false;
    CHECK(SdCard(missing).begin() == SdCard::Status::NoCard);
    FakeCard slow;
    slow.idleRepliesLeft = 1000000;
    CHECK(SdCard(slow).begin() == SdCard::Status::Timeout);
    CHECK(!slow.fast);
    FakeCard flaky;
    SdCard card(flaky);
    card.begin();
    std::uint8_t in[512];
    flaky.corruptReads = true;
    CHECK(card.readBlock(0, in) == SdCard::Status::BadCrc);
    flaky.stuckBusy = true;
    CHECK(card.readBlock(0, in) == SdCard::Status::Rejected);
}
TEST(csv_rows_match_the_header) {
    Snapshot s;
    s.uptimeMs = 5;
    s.monitors[0] = {true, 5200, -3};
    const auto header = csvHeader();
    const auto row = csvRow(s);
    const std::string h(header.data(), header.size()), r(row.data(), row.size());
    CHECK(!header.overflowed());
    CHECK_EQ(std::count(h.begin(), h.end(), ','), std::count(r.begin(), r.end(), ','));
    CHECK(r.rfind("5,0,0,0,0,5200,-3,,", 0) == 0);
    for (auto& m : s.monitors) m = {true, 40960, -40960};
    CHECK(!csvRow(s).overflowed());
}
