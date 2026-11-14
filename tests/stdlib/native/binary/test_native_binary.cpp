#include "test_harness.h"

#include "stdlib/native/eval.h"

void test_native_binary() {
    require_str(native_test::eval_output(
                    R"VX(fn main() {
  println(hex_encode(binary_pack("<iH", [1, 258])));
  println(hex_encode(binary_pack(">iH", [1, 258])));
  println(hex_encode(binary_pack("H", [1])));
  println(hex_encode(binary_pack("<s", ["hi"])));
  println(hex_encode(binary_pack(">2xH", [513])));
  println(binary_size("<3i2h"));
  println(binary_size(">bB"));
  println(binary_size(""));
}
)VX"),
                "010000000201\n000000010102\n0100\n020000006869\n00000201\n"
                "16\n2\n0\n",
                "pack honours byte order, padding, strings and fixed sizes");

    require_str(native_test::eval_output(
                    R"VX(fn main() {
  let signed = binary_unpack("bB", binary_pack("bB", [-1, 255]));
  println(signed[0]);
  println(signed[1]);
  let words = binary_unpack("<iH", hex_decode("010000000201"));
  println(words[0]);
  println(words[1]);
  let big = binary_unpack(">i", hex_decode("ffffffff"));
  println(big[0]);
  let wide = binary_unpack("q", binary_pack("q", [-9000000000]));
  println(wide[0]);
  let floats = binary_unpack("<f", binary_pack("<f", [1.5]));
  println(floats[0] == 1.5);
  let doubles = binary_unpack(">d", binary_pack(">d", [2.25]));
  println(doubles[0] == 2.25);
  let strings = binary_unpack("<s", binary_pack("<s", ["virex"]));
  println(strings[0]);
  let both = binary_unpack("<i2s", binary_pack("<i2s", [7, "a", "bc"]));
  println(both[0]);
  println(both[1]);
  println(both[2]);
}
)VX"),
                "-1\n255\n1\n258\n-1\n-9000000000\n1\n1\nvirex\n7\na\nbc\n",
                "unpack sign extends integers and round trips floats and text");

    require(native_test::run_fails(
                "fn main() { binary_pack(\"<i\", []); }\n"),
            "pack rejects a value count that does not match the format");
    require(native_test::run_fails(
                "fn main() { binary_pack(\"B\", [256]); }\n"),
            "pack rejects an unsigned byte above 255");
    require(native_test::run_fails(
                "fn main() { binary_pack(\"z\", []); }\n"),
            "pack rejects an unknown format code");
    require(native_test::run_fails(
                "fn main() { binary_pack(\"0i\", []); }\n"),
            "a repeat count must be positive");
    require(native_test::run_fails(
                "fn main() { binary_unpack(\"H\", hex_decode(\"010203\")); }\n"),
            "unpack rejects trailing bytes");
    require(native_test::run_fails(
                "fn main() { binary_unpack(\"H\", hex_decode(\"01\")); }\n"),
            "unpack rejects a short input");
    require(native_test::run_fails(
                "fn main() { binary_unpack(\"<s\", hex_decode(\"050000006869\")); }\n"),
            "unpack rejects a string that runs past the input");
    require(native_test::run_fails(
                "fn main() { binary_unpack(\">Q\", hex_decode(\"ffffffffffffffff\")); }\n"),
            "an unsigned 64 bit value above the int range raises");
    require(native_test::run_fails(
                "fn main() { binary_size(\"s\"); }\n"),
            "size refuses a variable length format");
}
