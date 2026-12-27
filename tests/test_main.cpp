#include "test.hpp"

int main() {
    for (const auto& c : test::cases()) {
        const int before = test::failures();
        c.run();
        std::cout << (test::failures() == before ? "ok    " : "FAIL  ") << c.name << "\n";
    }
    std::cout << test::cases().size() << " tests, " << test::failures() << " failed checks\n";
    return test::failures() != 0 || test::cases().empty();
}
