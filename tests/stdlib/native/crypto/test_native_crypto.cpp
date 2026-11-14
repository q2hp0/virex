#include "test_harness.h"

#include "stdlib/native/eval.h"

void test_native_crypto() {
    require_str(
        native_test::eval_output(
            "fn main() {\n"
            "  print(crypto.sha256(\"abc\"));\n"
            "  print(crypto.sha1(\"abc\"));\n"
            "  print(crypto.hmac_sha256(\"key\", \"The quick brown fox jumps "
            "over the lazy dog\"));\n"
            "}\n"),
        "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad\n"
        "a9993e364706816aba3e25717850c26c9cd0d89d\n"
        "f7bc83f430538424b13298e6aa6fb143ef4d59a14946175997479dbc2d1a3cd8\n",
        "sha256, sha1 and hmac vectors");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  return crypto.sha256_bytes(\"abc\") == "
                   "hex_decode(crypto.sha256(\"abc\")) &&\n"
                   "         len(crypto.sha256_bytes(\"abc\")) == 32;\n"
                   "}\n"),
               1, "sha256_bytes returns the raw digest");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  return crypto.crc32(\"123456789\") == 3421780262;\n"
                   "}\n"),
               1, "crc32 matches the standard check value");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  return len(crypto.random_bytes(16)) == 16 &&\n"
                   "         len(crypto.random_bytes(0)) == 0;\n"
                   "}\n"),
               1, "random bytes keep the requested length");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  let id = crypto.uuid4();\n"
                   "  return len(id) == 36 && index_of(id, \"-\") == 8 &&\n"
                   "         index_of(id, \"-\") >= 0;\n"
                   "}\n"),
               1, "uuid4 has the canonical shape");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  let low = crypto.random_int(3, 3);\n"
                   "  var seen = 0;\n"
                   "  var i = 0;\n"
                   "  while (i < 64) {\n"
                   "    let n = crypto.random_int(1, 6);\n"
                   "    if (n >= 1 && n <= 6) { seen = seen + 1; }\n"
                   "    i = i + 1;\n"
                   "  }\n"
                   "  return low == 3 && seen == 64;\n"
                   "}\n"),
               1, "random ints stay inside their bounds");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  return crypto.constant_time_equal(\"abc\", \"abc\") &&\n"
                   "         !crypto.constant_time_equal(\"abc\", \"abd\") &&\n"
                   "         !crypto.constant_time_equal(\"abc\", \"ab\");\n"
                   "}\n"),
               1, "constant time compare rejects length and byte mismatches");

    require(native_test::run_fails("fn main() { crypto.random_bytes(-1); }\n"),
            "random bytes reject a negative count");
    require(native_test::run_fails("fn main() { crypto.random_int(5, 1); }\n"),
            "random int rejects an inverted range");
}
