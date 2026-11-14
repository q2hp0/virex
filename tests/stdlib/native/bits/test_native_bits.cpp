#include "test_harness.h"

#include "stdlib/native/eval.h"

void test_native_bits() {
    require_eq(native_test::eval_int(
                   "fn main() { return bits_popcount(255); }\n"),
               8, "popcount counts set bits");

    require_eq(native_test::eval_int(
                   "fn main() { return bits_clz(1) == 61 && bits_ctz(8) == 3; }\n"),
               1, "clz and ctz use the 62 bit word");

    require_eq(native_test::eval_int(
                   "fn main() { return bits_rotl(1, 63) == 2 && "
                   "bits_rotr(2, 1) == 1; }\n"),
               1, "rotations wrap inside the word");

    require_eq(native_test::eval_int(
                   "fn main() { return bits_bswap16(4660) == 13330 && "
                   "bits_bswap32(1) == 16777216; }\n"),
               1, "byte swaps reverse the byte order");

    require_eq(native_test::eval_int(
                   "fn main() { return bits_get(8, 3) == 1 && "
                   "bits_set(0, 5) == 32 && bits_clear(32, 5) == 0 && "
                   "bits_toggle(0, 4) == 16; }\n"),
               1, "single bit helpers read and write one bit");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  let packed = bits_pack16(258);\n"
                   "  let words = bits_unpack16(packed);\n"
                   "  let wide = bits_pack64(72623859790382856);\n"
                   "  let back = bits_unpack64(wide);\n"
                   "  return len(packed) == 2 && len(words) == 1 && words[0] == 258 "
                   "&& back[0] == 72623859790382856;\n"
                   "}\n"),
               1, "pack and unpack round trip whole words");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  let packed = bits_pack32(16909060);\n"
                   "  let words = bits_unpack32(packed);\n"
                   "  return len(packed) == 4 && words[0] == 16909060;\n"
                   "}\n"),
               1, "pack32 writes four bytes big endian");

    require(native_test::run_fails("fn main() { bits_popcount(-1); }\n"),
            "negative words are rejected");
    require(native_test::run_fails("fn main() { bits_get(1, 62); }\n"),
            "bit index above the word width is rejected");
    require(native_test::run_fails("fn main() { bits_unpack16(\"a\"); }\n"),
            "unpack rejects a partial word");
}
