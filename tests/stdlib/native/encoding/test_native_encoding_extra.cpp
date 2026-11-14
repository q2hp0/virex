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

    require(native_test::run_fails("fn main() { base32_decode(\"1111\"); }\n"),
            "base32 rejects digits outside its alphabet");
    require(native_test::run_fails("fn main() { base64url_decode(\"a\"); }\n"),
            "base64url rejects a dangling character");
}
