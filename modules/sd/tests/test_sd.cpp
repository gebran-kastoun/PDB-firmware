#include <algorithm>
#include <deque>
#include <map>
#include <string>
#include <vector>

#include "pdb/csv_log.hpp"
#include "pdb/sd_card.hpp"
#include "test.hpp"

using namespace pdb;

namespace {
// Simulates a card's SPI mode, including CRC checks and being busy after commands.
class FakeCard final : public ISpiCard {
public:
    bool present = true, highCapacity = true, stuckBusy = false, corruptReads = false;
    int idleRepliesLeft = 3;
    std::map<std::uint32_t, std::vector<std::uint8_t>> blocks;
    bool fast = false;

    void select(bool s) override {
        selected_ = s;
        if (!s) {
            in_.clear();
            out_.clear();
        }
    }
    void setFast(bool f) override { fast = f; }
    std::uint32_t nowMs() override { return ++time_ / 50; }
    std::uint8_t transfer(std::uint8_t b) override {
        if (!present || !selected_) return 0xFF;
        if (!out_.empty()) {
            const auto r = out_.front();
            out_.pop_front();
            return r;
        }
        if (writing_) {
            receiveData(b);
            return 0xFF;
        }
        if (stuckBusy && ready_) return 0x00;
        if (in_.empty() && (b & 0xC0) != 0x40) return 0xFF;
        in_.push_back(b);
        if (in_.size() == 6) run();
        return 0xFF;
    }

private:
    void receiveData(std::uint8_t b) {
        if (in_.empty() && b != 0xFE) return;
        in_.push_back(b);
        if (in_.size() < 1 + 512 + 2) return;
        std::vector<std::uint8_t> data(in_.begin() + 1, in_.begin() + 513);
        const bool good = SdCard::crc16(data.data(), 512) == ((in_[513] << 8) | in_[514]);
        if (good) blocks[target_] = data;
        in_.clear();
        writing_ = false;
        out_ = {static_cast<std::uint8_t>(good ? 0xE5 : 0xEB), 0x00, 0x00, 0x00};
    }
    void run() {
        const int cmd = in_[0] & 0x3F;
        const std::uint32_t arg = (std::uint32_t{in_[1]} << 24) | (std::uint32_t{in_[2]} << 16) |
                                  (std::uint32_t{in_[3]} << 8) | in_[4];
        const bool crcOk = in_[5] == ((SdCard::crc7(in_.data(), 5) << 1) | 1);
        in_.clear();
        out_.push_back(0xFF);
        if (!crcOk) return out_.push_back(0x08);
        const std::uint8_t idle = ready_ ? 0 : 1;
        const std::uint32_t block = highCapacity ? arg : arg / 512;
        switch (cmd) {
            case 0: ready_ = false; out_.push_back(1); break;
            case 8: for (int v : {1, 0, 0, 1, 0xAA}) out_.push_back(static_cast<std::uint8_t>(v)); break;
            case 55: out_.push_back(idle); break;
            case 41:
                if (idleRepliesLeft > 0) --idleRepliesLeft; else ready_ = true;
                out_.push_back(ready_ ? 0 : 1);
                break;
            case 58:
                for (int v : {0, highCapacity ? 0xC0 : 0x80, 0xFF, 0x80, 0}) out_.push_back(static_cast<std::uint8_t>(v));
                break;
            case 16: case 59: out_.push_back(0); break;
            case 17: {
                auto data = blocks.count(block) ? blocks[block] : std::vector<std::uint8_t>(512, 0);
                const auto crc = SdCard::crc16(data.data(), 512);
                if (corruptReads) data[100] ^= 1;
                out_.push_back(0);
                out_.push_back(0xFF);
                out_.push_back(0xFE);
                out_.insert(out_.end(), data.begin(), data.end());
                out_.push_back(static_cast<std::uint8_t>(crc >> 8));
                out_.push_back(static_cast<std::uint8_t>(crc & 0xFF));
                break;
            }
            case 24: out_.push_back(0); target_ = block; writing_ = true; break;
            default: out_.push_back(4); break;
        }
    }
    std::vector<std::uint8_t> in_;
    std::deque<std::uint8_t> out_;
    std::uint32_t time_ = 0, target_ = 0;
    bool selected_ = false, ready_ = false, writing_ = false;
};
}  // namespace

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
