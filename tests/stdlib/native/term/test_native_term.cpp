#include "test_harness.h"

#include "stdlib/native/eval.h"

void test_native_term() {
    require_str(native_test::eval_output(
                    "fn main() {\n"
                    "  println(term_strip(\"\\x1b[31mred\\x1b[0m\"));\n"
                    "  println(term_visible_len(\"\\x1b[1mbold\\x1b[0m\"));\n"
                    "  println(term_strip(\"\\x1b]8;;https://example.test\\x1b\\\\link\\x1b]8;;\\x1b\\\\\"));\n"
                    "  println(term_width() >= 1);\n"
                    "  println(term_height() >= 1);\n"
                    "}\n"),
                "red\n4\nlink\n1\n1\n",
                "escape stripping keeps the visible text and width sane");

    require_str(native_test::eval_output(
                    "fn main() {\n"
                    "  print(term_color(\"x\", 31));\n"
                    "  print(term_style(\"y\", [\"bold\", \"bg:12\"]));\n"
                    "  print(term_style(\"z\", []));\n"
                    "  print(term_cursor(2, 3));\n"
                    "  print(term_clear());\n"
                    "  print(term_link(\"site\", \"https://example.test\"));\n"
                    "}\n"),
                "\x1b[31mx\x1b[0m\n\x1b[1;48;5;12my\x1b[0m\nz\n"
                "\x1b[2;3H\n\x1b[2J\x1b[H\n"
                "\x1b]8;;https://example.test\x1b\\site\x1b]8;;\x1b\\\n",
                "ansi helpers emit the sequences their names promise");

    require(native_test::run_fails("fn main() { term_color(\"x\", 300); }\n"),
            "term_color rejects a code above 255");
    require(native_test::run_fails(
                "fn main() { term_style(\"x\", [\"sparkle\"]); }\n"),
            "term_style rejects an unknown attribute");
    require(native_test::run_fails("fn main() { term_cursor(0, 1); }\n"),
            "term_cursor counts from one");
    require(native_test::run_fails(
                "fn main() { term_link(\"x\", \"bad\\nurl\"); }\n"),
            "term_link rejects a control character in the url");
}
