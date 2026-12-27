#include <cstdint>
#include <string>

#include "pdb/text_builder.hpp"
#include "test.hpp"

TEST(text_builder_formats_numbers) {
    pdb::TextBuilder<64> t;
    t.add("a=").addInt(0).add(',').addInt(-40960).add(',').addInt(INT64_MIN).add(',').addHex(0x3F, 4);
    CHECK(std::string(t.data(), t.size()) == "a=0,-40960,-9223372036854775808,003F");
    CHECK(!t.overflowed());
}
TEST(text_builder_never_writes_past_its_end) {
    pdb::TextBuilder<4> t;
    t.add("abcdef");
    CHECK(std::string(t.data(), t.size()) == "abcd");
    CHECK(t.overflowed());
}
