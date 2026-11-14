#include "test_harness.h"

#include "stdlib/native/eval.h"

void test_native_regex() {
    require_str(native_test::eval_output(
                    R"VX(fn main() {
  println(regex_match("^a[0-9]+$", "a42"));
  println(regex_match("^a[0-9]+$", "a4x"));
  println(regex_match("HELLO", "hello", 1));
  println(regex_valid("a(b"));
  println(regex_valid("a(b)"));
  println(regex_escape("a.b*c"));
}
)VX"),
                "1\n0\n1\n0\n1\na\\.b\\*c\n",
                "match, case flag, validity and escaping agree");

    require_str(native_test::eval_output(
                    R"VX(fn main() {
  let found = regex_find("([a-z]+)-([0-9]+)", "id-42");
  println(get(found, "match"));
  println(get(found, "start"));
  println(get(found, "end"));
  let groups = get(found, "groups");
  println(groups[0]);
  println(groups[1]);
  println(regex_find("^x", "abc") == null);
}
)VX"),
                "id-42\n0\n5\nid\n42\n1\n",
                "find reports the span and capture groups");

    require_str(native_test::eval_output(
                    R"VX(fn main() {
  let all = regex_find_all("[0-9]+", "a1 b22 c333");
  println(len(all));
  println(get(all[1], "match"));
  println(get(all[2], "start"));
  println(regex_replace("([0-9]+)", "n1 n22", "<$1>"));
  println(regex_replace("([a-z])([0-9])", "a1 b2", "$2$1"));
  println(regex_replace("o", "foo", "0"));
  let parts = regex_split("[,;]", "a,b;c");
  println(len(parts));
  println(parts[2]);
  println(regex_replace("$", "abc", "!"));
}
)VX"),
                "3\n22\n8\nn<1> n<22>\n1a 2b\nf00\n3\nc\nabc!\n",
                "find all, replacement expansion and split share spans");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  let all = regex_find_all(\"a*\", \"ba\");\n"
                   "  return len(all) == 3 && get(all[0], \"match\") == \"\";\n"
                   "}\n"),
               1, "an empty match advances instead of looping forever");

    require(native_test::run_fails(
                "fn main() { regex_match(\"a(\", \"a\"); }\n"),
            "an invalid pattern raises in regex_match");
    require(native_test::run_fails(
                "fn main() { regex_find(\"a\", \"a\", 9); }\n"),
            "regex_find rejects flags outside the documented bits");
}
