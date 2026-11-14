#include "test_harness.h"

#include "stdlib/native/eval.h"

void test_native_glob() {
    require_str(native_test::eval_output(
                    R"VX(fn main() {
  println(glob_match("*.vx", "main.vx"));
  println(glob_match("*.vx", "main.vxc"));
  println(glob_match("a[0-9]?", "a7z"));
  println(glob_match("a[!0-9]?", "abz"));
  println(glob_match("[a-c]at", "bat"));
  println(glob_match("data?.txt", "data1.txt"));
  println(glob_match("*", ""));
  println(glob_match("a\\*b", "a*b"));
  println(glob_match("a\\*b", "axb"));
}
)VX"),
                "1\n0\n1\n1\n1\n1\n1\n1\n0\n",
                "star, question, class and escape behave like a shell");

    require_str(native_test::eval_output(
                    R"VX(fn main() {
  let names = glob_filter("*.vx", ["a.vx", "b.txt", "c.vx", "dir.d.vx"]);
  println(len(names));
  println(names[0]);
  println(names[2]);
  println(glob_has_magic("plain.txt"));
  println(glob_has_magic("a\\*b"));
  println(glob_has_magic("a?b"));
  println(glob_escape("a*b[c]"));
  println(glob_match(glob_escape("a*b"), "a*b"));
}
)VX"),
                "3\na.vx\ndir.d.vx\n0\n0\n1\na\\*b\\[c\\]\n1\n",
                "filter keeps order and escaping makes a pattern literal");

    require_str(native_test::eval_output(
                    R"VX(fn main() {
  let dir = fs_temp_dir();
  write_file(path_join(dir, "one.vx"), "1");
  write_file(path_join(dir, "two.vx"), "2");
  write_file(path_join(dir, "skip.txt"), "3");
  let found = glob_files(path_join(dir, "*.vx"));
  println(len(found));
  println(basename(found[0]));
  println(basename(found[1]));
  fs_remove_all(dir);
  println(len(glob_files(path_join(dir, "*.vx"))));
}
)VX"),
                "2\none.vx\ntwo.vx\n0\n",
                "glob_files expands a directory in sorted order");

    require(native_test::run_fails(
                "fn main() { glob_match(\"a\", 1); }\n"),
            "glob_match rejects a non string subject");
    require(native_test::run_fails(
                "fn main() { glob_filter(\"*\", \"not a list\"); }\n"),
            "glob_filter rejects a non list input");
}
