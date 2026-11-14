#include "test_harness.h"

#include "stdlib/native/eval.h"

void test_native_text() {
    require_str(native_test::eval_output(
                    "fn main() {\n"
                    "  println(text_trim_start(\"  hi  \"));\n"
                    "  println(text_trim_end(\"  hi  \"));\n"
                    "  println(text_pad_left(\"7\", 3, \"0\"));\n"
                    "  println(text_pad_right(\"x\", 4, \"ab\"));\n"
                    "  println(text_utf8_from_codepoints([104, 233]));\n"
                    "}\n"),
                "hi  \n  hi\n007\nxaba\nh\u00e9\n",
                "trim, pad and code point encoding keep their shapes");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  let lines = text_lines(\"a\\nb\\n\");\n"
                   "  let words = text_words(\"  one  two three \");\n"
                   "  return len(lines) == 2 && lines[1] == \"b\" && len(words) == 3 "
                   "&& words[2] == \"three\";\n"
                   "}\n"),
               1, "lines and words split on their separators");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  return text_is_ascii(\"abc\") == 1 &&\n"
                   "         text_is_ascii(\"caf\u00e9\") == 0 &&\n"
                   "         text_utf8_valid(\"h\u00e9llo\") == 1 &&\n"
                   "         text_utf8_count(\"h\u00e9llo\") == 5;\n"
                   "}\n"),
               1, "ascii and utf8 checks agree on short samples");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  let points = text_utf8_codepoints(\"h\u00e9\");\n"
                   "  return len(points) == 2 && points[0] == 104 && points[1] == 233 &&\n"
                   "         text_utf8_from_codepoints(points) == \"h\u00e9\";\n"
                   "}\n"),
               1, "utf8 decode and encode round trip");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  let empty = text_lines(\"\");\n"
                   "  let narrow = text_pad_left(\"wide\", 2, \".\");\n"
                   "  return len(empty) == 0 && narrow == \"wide\";\n"
                   "}\n"),
               1, "empty text and short padding keep the input");

    require(native_test::run_fails(
                "fn main() { text_pad_left(\"x\", -1, \".\"); }\n"),
            "negative padding is rejected");
    require(native_test::run_fails(
                "fn main() { text_utf8_from_codepoints([55296]); }\n"),
            "surrogate code points are rejected");
}
