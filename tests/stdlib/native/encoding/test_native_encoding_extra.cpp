#include "test_harness.h"

#include "stdlib/native/eval.h"

void test_native_encoding_extra() {
    require_str(native_test::eval_output(
                    "fn main() {\n"
                    "  println(base32_encode(\"hello\"));\n"
                    "  println(base32_decode(\"NBSWY3DP\"));\n"
                    "  println(base64url_encode(\"hello?~\"));\n"
                    "  println(base64url_decode(\"aGVsbG8_fg\"));\n"
                    "}\n"),
                "NBSWY3DP\nhello\naGVsbG8_fg\nhello?~\n",
                "base32 and base64url round trip their alphabets");

    require_str(native_test::eval_output(
                    "fn main() { print(encoding_hexdump(\"abc\")); }\n"),
                "00000000  616263                            |abc|\n",
                "hexdump shows offset, bytes and text");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  let sample = base64_decode(\"AAEC\");\n"
                   "  return base32_decode(base32_encode(sample)) == sample &&\n"
                   "         base64url_decode(base64url_encode(sample)) == sample;\n"
                   "}\n"),
               1, "codecs carry bytes outside printable ascii");

    require_str(native_test::eval_output(
                    R"VX(fn main() {
  println(base85_encode("hello"));
  println(base85_decode("BOu!rDZ"));
  println(base85_encode("Man "));
  println(base85_encode("hello world"));
  println(base85_encode("\x00\x00\x00\x00"));
  println(hex_encode(base85_decode("z")));
  println(hex_encode(base85_decode("BOu!rDZ~>")));
  println(z85_encode(hex_decode("864fd26fb559f75b")));
  println(hex_encode(z85_decode("HelloWorld")));
}
)VX"),
                "BOu!rDZ\nhello\n9jqo^\nBOu!rD]j7BEbo7\nz\n00000000\n"
                "68656c6c6f\nHelloWorld\n864fd26fb559f75b\n",
                "ascii85 and z85 encode the standard vectors");

    require(native_test::run_fails("fn main() { base85_decode(\"!\"); }\n"),
            "ascii85 rejects a one character tail");
    require(native_test::run_fails("fn main() { z85_encode(\"abc\"); }\n"),
            "z85 requires a whole number of four byte groups");
    require(native_test::run_fails("fn main() { z85_decode(\"abcd\"); }\n"),
            "z85 requires five characters per group");
    require(native_test::run_fails("fn main() { z85_decode(\"~~~~~\"); }\n"),
            "z85 rejects characters outside its alphabet");
    require(native_test::run_fails("fn main() { base32_decode(\"1111\"); }\n"),
            "base32 rejects digits outside its alphabet");
    require(native_test::run_fails("fn main() { base64url_decode(\"a\"); }\n"),
            "base64url rejects a dangling character");
}
