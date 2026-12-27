// Minimal unit test framework: TEST(name) { CHECK(...); CHECK_EQ(a, b); }
#pragma once
#include <iostream>
#include <vector>

namespace test {
struct Case {
    const char* name;
    void (*run)();
};
inline std::vector<Case>& cases() {
    static std::vector<Case> all;
    return all;
}
inline int& failures() {
    static int count = 0;
    return count;
}
struct Register {
    Register(const char* name, void (*run)()) { cases().push_back({name, run}); }
};
inline void fail(const char* file, int line) {
    ++failures();
    std::cerr << "  FAILED " << file << ":" << line << "  ";
}
}  // namespace test

#define TEST(name)                                       \
    static void test_##name();                           \
    static test::Register reg_##name(#name, test_##name); \
    static void test_##name()

#define CHECK(cond)                             \
    do {                                        \
        if (!(cond)) {                          \
            test::fail(__FILE__, __LINE__);     \
            std::cerr << #cond << "\n";         \
        }                                       \
    } while (0)

#define CHECK_EQ(actual, expected)                                                     \
    do {                                                                               \
        const auto a_ = (actual);                                                      \
        const auto e_ = (expected);                                                    \
        if (!(a_ == e_)) {                                                             \
            test::fail(__FILE__, __LINE__);                                            \
            std::cerr << #actual << " is " << +a_ << ", expected " << +e_ << "\n";     \
        }                                                                              \
    } while (0)
