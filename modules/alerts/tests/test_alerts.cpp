#include "fakes.hpp"
#include "pdb/alert_watcher.hpp"
#include "test.hpp"

using namespace pdb;

// Behaves like the real chips: pulls its line low until its flag is read.
class FakeMonitors final : public IAlertSource {
public:
    explicit FakeMonitors(fake::Gpio& g) : gpio(g) { drive(); }
    void trip(std::size_t i) {
        flags |= 1u << i;
        drive();
    }
    bool readAlert(std::size_t i, bool& over) override {
        ++reads;
        if (broken) return false;
        over = (flags >> i) & 1u;
        flags &= ~(1u << i);
        drive();
        return true;
    }
    void drive() {
        for (Pin p : kAlertLines) gpio.setInput(p, true);
        for (std::size_t i = 0; i < kMonitors.size(); ++i) {
            if ((flags >> i) & 1u) gpio.setInput(kMonitors[i].alert, false);
        }
    }
    fake::Gpio& gpio;
    unsigned flags = 0;
    int reads = 0;
    bool broken = false;
};

TEST(quiet_lines_cause_no_i2c_traffic) {
    fake::Gpio gpio;
    FakeMonitors m(gpio);
    AlertWatcher w(gpio, m);
    w.update();
    CHECK_EQ(m.reads, 0);
    CHECK_EQ(w.warnings(), 0);
}
TEST(finds_the_right_monitor_even_on_shared_lines) {
    for (std::size_t i = 0; i < kMonitors.size(); ++i) {
        fake::Gpio gpio;
        FakeMonitors m(gpio);
        AlertWatcher w(gpio, m);
        m.trip(i);
        w.update();
        CHECK_EQ(w.warnings(), 1 << i);
        CHECK_EQ(w.unexplained(), 0u);
    }
}
TEST(two_on_the_same_line_are_both_reported) {
    fake::Gpio gpio;
    FakeMonitors m(gpio);
    AlertWatcher w(gpio, m);
    m.trip(4);
    m.trip(5);
    w.update();
    CHECK_EQ(w.warnings(), 0x30);
}
TEST(warning_stays_until_cleared) {
    fake::Gpio gpio;
    FakeMonitors m(gpio);
    AlertWatcher w(gpio, m);
    m.trip(7);
    w.update();
    w.update();
    CHECK_EQ(w.warnings(), 0x80);
    w.clear();
    w.update();
    CHECK_EQ(w.warnings(), 0);
    m.trip(7);
    w.update();
    CHECK_EQ(w.warnings(), 0x80);
}
TEST(unreadable_monitor_is_counted_not_guessed) {
    fake::Gpio gpio;
    FakeMonitors m(gpio);
    m.broken = true;
    AlertWatcher w(gpio, m);
    m.trip(0);
    w.update();
    CHECK_EQ(w.warnings(), 0);
    CHECK_EQ(w.unexplained(), 1u);
}
