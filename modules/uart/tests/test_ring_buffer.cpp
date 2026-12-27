#include "pdb/ring_buffer.hpp"
#include "test.hpp"

using pdb::RingBuffer;

TEST(empty_buffer_has_nothing_to_pop) {
    RingBuffer<char, 4> b;
    char c = 0;
    CHECK(!b.pop(c));
    CHECK_EQ(b.space(), 4u);
}
TEST(comes_out_in_order) {
    RingBuffer<char, 4> b;
    for (char c : {'a', 'b', 'c', 'd'}) CHECK(b.push(c));
    for (char want : {'a', 'b', 'c', 'd'}) {
        char got = 0;
        CHECK(b.pop(got));
        CHECK_EQ(got, want);
    }
}
TEST(full_buffer_refuses_and_keeps_old_data) {
    RingBuffer<int, 2> b;
    CHECK(b.push(1));
    CHECK(b.push(2));
    CHECK(!b.push(3));
    int got = 0;
    CHECK(b.pop(got));
    CHECK_EQ(got, 1);
}
TEST(survives_many_wraps) {
    RingBuffer<int, 8> b;
    int next = 0;
    for (int i = 0; i < 1000; i += 5) {
        for (int k = 0; k < 5; ++k) CHECK(b.push(i + k));
        for (int k = 0; k < 5; ++k) {
            int got = -1;
            CHECK(b.pop(got));
            CHECK_EQ(got, next++);
        }
    }
    CHECK_EQ(b.size(), 0u);
}
