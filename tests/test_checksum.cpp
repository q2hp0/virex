#include "test_harness.h"

#include "common/checksum.h"
#include <cstring>
#include <string>

void test_checksum() {
    using namespace virex;

    const char* a = "virex";
    const char* b = "virex";
    const char* c = "virex!";

    require_eq(static_cast<std::int64_t>(fnv1a(a, std::strlen(a))),
               static_cast<std::int64_t>(fnv1a(b, std::strlen(b))),
               "same bytes hash the same with fnv1a");
    // equal input and different input are the only properties anything here relies on
    require(fnv1a(a, std::strlen(a)) != fnv1a(c, std::strlen(c)), "different bytes hash differently");

    require_eq(static_cast<std::int64_t>(crc32_of(a, std::strlen(a))),
               static_cast<std::int64_t>(crc32_of(b, std::strlen(b))),
               "same bytes crc the same");
    require(crc32_of(a, std::strlen(a)) != crc32_of(c, std::strlen(c)), "different bytes crc differently");

    // published answers, not values this code produced. a stable wrong hash is
    // worse than no hash because it looks trustworthy
    require_eq(static_cast<std::int64_t>(adler32_of("", 0)), 1,
               "adler32 of nothing");
    require_eq(static_cast<std::int64_t>(adler32_of("abc", 3)),
               static_cast<std::int64_t>(0x024d0127u),
               "adler32 of abc");
    require_eq(static_cast<std::int64_t>(adler32_of("Wikipedia", 9)),
               static_cast<std::int64_t>(0x11e60398u),
               "adler32 of Wikipedia");
    require_str(sha256_hex("", 0),
                "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
                "sha256 of nothing");
    require_str(sha256_hex("abc", 3),
                "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
                "sha256 of abc");

    const std::string fills_tail =
        "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    require_str(sha256_hex(fills_tail.data(), fills_tail.size()),
                "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1",
                "sha256 needing a second padding block");

    const std::string whole_block(64, 'a');
    require_str(sha256_hex(whole_block.data(), whole_block.size()),
                "ffe054fe7ae0cb6dc65c3af9b61d5209f439851db43d0ba5997337df154668eb",
                "sha256 of an exact block");
}
