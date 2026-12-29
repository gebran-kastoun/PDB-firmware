#include <map>

#include "fake_card.hpp"
#include "fakes.hpp"
#include "pdb/boot.hpp"
#include "pdb/pdb_app.hpp"
#include "test.hpp"

#include "fatfs_port.hpp"  // last, see the note in it

using namespace pdb;

// INA226s that compare current with their programmed limit and latch the ALERT line,
// like the real chips.
class SimBus final : public II2cBus {
public:
    explicit SimBus(fake::Gpio& g) : gpio(g) {
        for (const auto& m : kMonitors) regs.devices[m.address][Ina226::kManufacturerId] = 0x5449;
        convert();
    }
    void setMilliAmp(std::size_t i, std::int32_t mA) {
        regs.devices[kMonitors[i].address][Ina226::kShuntVoltage] =
            static_cast<std::uint16_t>(mA * kMonitors[i].shuntMicroOhm / 2500);
    }
    void convert() {
        for (Pin p : kAlertLines) gpio.setInput(p, true);
        for (const auto& m : kMonitors) {
            auto& r = regs.devices[m.address];
            const bool over = static_cast<std::int16_t>(r[Ina226::kShuntVoltage]) >
                              static_cast<std::int16_t>(r[Ina226::kAlertLimit]);
            if ((r[Ina226::kMaskEnable] & 0x8000) != 0 && over) r[Ina226::kMaskEnable] |= 0x0010;
            if ((r[Ina226::kMaskEnable] & 0x0010) != 0) gpio.setInput(m.alert, false);
        }
    }
    bool write(std::uint8_t a, const std::uint8_t* d, std::size_t n) override { return regs.write(a, d, n); }
    bool writeRead(std::uint8_t a, const std::uint8_t* tx, std::size_t tn, std::uint8_t* rx,
                   std::size_t rn) override {
        const bool ok = regs.writeRead(a, tx, tn, rx, rn);
        if (tx[0] == Ina226::kMaskEnable) regs.devices[a][Ina226::kMaskEnable] &= 0xFFEF;
        return ok;
    }
    fake::Gpio& gpio;
    fake::I2cBus regs;
};

// Decodes the battery messages the way a Pixhawk would.
struct CanPort final : ICanPort {
    CanardInstance pixhawk{};
    alignas(8) std::uint8_t memory[4096];
    std::map<int, unsigned> batteryFlags;  // newest flags by battery ID: 1 = in use, 32 = overload
    int sent = 0;
    bool connected = true;
    CanPort() {
        canardInit(&pixhawk, memory, sizeof memory,
                   [](CanardInstance* c, CanardRxTransfer* t) {
                       std::uint8_t id = 0;
                       std::uint16_t flags = 0;
                       canardDecodeScalar(t, 144, 8, false, &id);
                       canardDecodeScalar(t, 112, 11, false, &flags);
                       static_cast<CanPort*>(canardGetUserReference(c))->batteryFlags[id] = flags;
                   },
                   [](const CanardInstance*, std::uint64_t* signature, std::uint16_t id, CanardTransferType,
                      std::uint8_t) {
                       *signature = 0x249C26548A711966ull;
                       return id == 1092;
                   },
                   this);
        canardSetLocalNodeID(&pixhawk, 10);
    }
    bool send(const CanFrame& f) override {
        if (!connected) return false;
        ++sent;
        CanardCANFrame frame{};
        frame.id = f.id | CANARD_CAN_FRAME_EFF;
        frame.data_len = f.length;
        for (std::size_t i = 0; i < f.length; ++i) frame.data[i] = f.data[i];
        canardHandleRxFrame(&pixhawk, &frame, std::uint64_t{clock->nowMs()} * 1000);
        return true;
    }
    // The firmware polls this every time round, so it shows how long anything held it up.
    bool receive(CanFrame&) override {
        const std::uint32_t now = clock->nowMs();
        if (now - lastPollMs > longestPauseMs) longestPauseMs = now - lastPollMs;
        lastPollMs = now;
        const bool lit = !gpio->read(kHeartbeatN);
        if (lit && !wasLit) ++flashes;
        wasLit = lit;
        return false;
    }
    fake::FakeCard* clock = nullptr;
    fake::Gpio* gpio = nullptr;
    int flashes = 0;
    bool wasLit = false;
    std::uint32_t lastPollMs = 0, longestPauseMs = 0;
};

struct Rig {
    fake::Gpio gpio;
    SimBus bus{gpio};
    fake::Serial serial;
    CanPort can;
    fake::FakeCard sd;
    PdbApp app{gpio, bus, serial, can, {}, sd};
    std::uint32_t nextConvertMs = 0;
    explicit Rig(bool withCard = false) {
        can.clock = &sd;
        can.gpio = &gpio;
        sd.present = withCard;
        if (withCard) formatCard();
        applySafeBootState(gpio);
        gpio.setInput(kLogic3v3PowerGood, true);
        can.lastPollMs = sd.nowMs();
        app.begin(sd.nowMs());
        run(100);
    }
    void formatCard() {
        static BYTE work[4096];
        SdCard card(sd);
        fatfs::useCard(&card);
        fatfs::testCardSectors = 16384;
        const MKFS_PARM options{FM_FAT, 0, 0, 0, 0};
        CHECK_EQ(f_mkfs("", &options, work, sizeof work), FR_OK);
    }
    std::string readLog() {
        static FATFS fs;
        static FIL f;
        static char text[60000];
        SdCard card(sd);
        fatfs::useCard(&card);
        UINT n = 0;
        CHECK_EQ(f_mount(&fs, "", 1), FR_OK);
        CHECK_EQ(f_open(&f, "LOG00001.CSV", FA_READ), FR_OK);
        CHECK_EQ(f_read(&f, text, sizeof text, &n), FR_OK);
        f_mount(nullptr, "", 0);
        return {text, n};
    }
    void run(std::uint32_t ms) {
        can.flashes = 0;
        const std::uint32_t start = sd.nowMs();
        while (sd.nowMs() - start < ms) {
            sd.advanceUs(1000);
            for (const auto& c : kChannels) {
                gpio.setInput(c.status, c.statusKind == StatusKind::FaultN || !gpio.read(c.off));
            }
            if (sd.nowMs() >= nextConvertMs) {
                bus.convert();
                nextConvertMs = sd.nowMs() + 35;
            }
            app.update(sd.nowMs());
        }
    }
    std::string send(const char* text) {
        serial.sent.clear();
        serial.incoming = text;
        run(1);
        return serial.sent;
    }
};

TEST(healthy_board_reports_everything_good) {
    Rig r;
    CHECK(r.send("status\n").find(",7F,7F,1,0000,") != std::string::npos);
    r.run(10000);
    CHECK_EQ(r.can.flashes, 10);  // normal heartbeat
    CHECK(r.can.sent > 100);
}
TEST(overcurrent_warns_everywhere_but_keeps_power_on) {
    Rig r;
    r.bus.setMilliAmp(3, 18000);
    r.run(200);
    CHECK(r.send("status\n").find(",7F,7F,1,0008,") != std::string::npos);
    r.run(10000);
    CHECK_EQ(r.can.flashes, 50);  // warning heartbeat
    CHECK_EQ(r.can.batteryFlags.size(), kMonitors.size());
    // CH4 is battery 4, and only that one is overloaded.
    for (const auto& [id, flags] : r.can.batteryFlags) CHECK_EQ(flags, id == 4 ? 33u : 1u);
    for (const auto& c : kChannels) CHECK(!r.gpio.at(c.off).everDrivenHigh);
}
TEST(turning_a_channel_off_on_purpose_is_not_a_fault) {
    Rig r;
    CHECK(r.send("ch 6 off\n").rfind("$OK*", 0) == 0);
    r.run(100);
    CHECK(r.send("status\n").find(",5F,5F,1,0000,") != std::string::npos);
    r.run(10000);
    CHECK_EQ(r.can.flashes, 10);
}
TEST(dead_i2c_and_can_leave_control_working) {
    Rig r;
    r.bus.regs.failAll = true;
    r.can.connected = false;
    r.run(3000);
    CHECK(r.send("ch 3 off\n").rfind("$OK*", 0) == 0);
    CHECK(r.gpio.read(kChannels[2].off));
    r.run(12000);
    CHECK_EQ(r.can.flashes, 20);  // fault heartbeat
}
TEST(real_readings_and_warnings_reach_the_sd_log) {
    Rig r(true);
    r.bus.setMilliAmp(3, 18000);
    r.run(5000);
    const std::string log = r.readLog();
    CHECK(log.rfind("uptime_ms,", 0) == 0);
    CHECK(log.find(",127,127,1,8,") != std::string::npos);  // all on, all good, CH4 warning
    CHECK(log.find(",18000,") != std::string::npos);
}
TEST(removing_the_sd_card_changes_nothing_else) {
    Rig r(true);
    r.run(2000);
    r.sd.present = false;
    r.run(10000);
    CHECK_EQ(r.can.flashes, 10);
    CHECK(r.send("ch 3 off\n").rfind("$OK*", 0) == 0);
}
TEST(very_slow_sd_card_holds_nothing_up) {
    Rig r(true);
    r.sd.busyMs = 400;
    const std::uint32_t start = r.sd.nowMs();
    r.run(10000);
    // The last save can finish after the 10 s are up, so compare with the real time.
    const int seconds = static_cast<int>((r.sd.nowMs() - start) / 1000);
    CHECK(r.can.longestPauseMs <= 5);
    CHECK(r.can.flashes >= seconds && r.can.flashes <= seconds + 1);  // one flash a second
    CHECK(r.send("ch 6 off\n").rfind("$OK*", 0) == 0);
}
