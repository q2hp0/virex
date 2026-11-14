#include "test_harness.h"

#include "common/bitset.h"

void test_bitset() {
    using namespace virex;

    bitset b(100);
    require_eq(static_cast<std::int64_t>(b.count()), 0, "starts with nothing set");

    b.set(0);
    b.set(63);
    b.set(64);
    b.set(99);
    require_eq(static_cast<std::int64_t>(b.count()), 4, "four bits set");
    require(b.test(63), "bit 63 set");
    require(b.test(64), "bit 64 set, crosses word boundary");
    // bit 64 is the first bit of the second word, which is where indexing usually breaks
    require(!b.test(1), "bit 1 not set");

    b.clear(63);
    require(!b.test(63), "bit 63 cleared");
    require_eq(static_cast<std::int64_t>(b.count()), 3, "count dropped after clear");

    b.clear_all();
    require_eq(static_cast<std::int64_t>(b.count()), 0, "clear_all wipes everything");
}
