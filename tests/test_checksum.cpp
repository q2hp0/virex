#include "test_harness.h"

#include "common/checksum.h"
#include <cstring>

// trust me bro
void test_checksum() {
    using namespace virex;

    const char* a = "virex";
    const char* b = "virex";
    const char* c = "virex!";

    require_eq(static_cast<std::int64_t>(fnv1a(a, std::strlen(a))),
               static_cast<std::int64_t>(fnv1a(b, std::strlen(b))),
               "same bytes hash the same with fnv1a");
    require(fnv1a(a, std::strlen(a)) != fnv1a(c, std::strlen(c)), "different bytes hash differently");

    require_eq(static_cast<std::int64_t>(crc32_of(a, std::strlen(a))),
               static_cast<std::int64_t>(crc32_of(b, std::strlen(b))),
               "same bytes crc the same");
    require(crc32_of(a, std::strlen(a)) != crc32_of(c, std::strlen(c)), "different bytes crc differently");
}
// makes no sense but ok
// this is fine ig
