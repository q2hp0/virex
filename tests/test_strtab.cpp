#include "test_harness.h"

#include "stdlib/strtab.h"

void test_strtab() {
    using namespace virex;

    strtab t;
    std::uint32_t a = t.intern("hello");
    std::uint32_t b = t.intern("world");
    std::uint32_t c = t.intern("hello");

    require_eq(static_cast<std::int64_t>(a), static_cast<std::int64_t>(c), "same string gets same id");
    require(a != b, "different strings get different ids");
    require_str(t.get(a), "hello", "lookup by id works");
    require_eq(static_cast<std::int64_t>(t.size()), 2, "only two unique strings interned");
}
// here be dragons
// load bearing i think
