#include "test_harness.h"

#include "stdlib/native/eval.h"

void test_native_semver() {
    require_str(native_test::eval_output(
                    R"VX(fn main() {
  let v = semver_parse("v1.2.3-alpha.1+build.5");
  println(get(v, "major"));
  println(get(v, "minor"));
  println(get(v, "patch"));
  println(semver_format(v));
  println(semver_parse("1.2") == null);
  println(semver_is_valid("1.2.3"));
  println(semver_is_valid("1.2"));
  println(semver_is_valid("01.2.3"));
  println(semver_is_valid("1.2.3-01"));
}
)VX"),
                "1\n2\n3\n1.2.3-alpha.1+build.5\n1\n1\n0\n0\n0\n",
                "parse keeps identifiers and rejects malformed versions");

    require_str(native_test::eval_output(
                    R"VX(fn main() {
  println(semver_compare("1.2.3", "1.2.4"));
  println(semver_compare("1.2.3", "1.2.3"));
  println(semver_compare("1.2.3-alpha", "1.2.3"));
  println(semver_compare("1.2.3-alpha.1", "1.2.3-alpha.beta"));
  println(semver_compare("1.2.3-alpha.10", "1.2.3-alpha.9"));
  println(semver_bump("1.2.3-alpha+build", "minor"));
  println(semver_bump("1.2.3", "major"));
  println(semver_bump("1.2.3", "patch"));
  let sorted = semver_sort(["1.0.0", "1.0.0-rc.1", "1.0.0-alpha",
                            "1.0.0-alpha.1", "0.9.9"]);
  println(join(sorted, " "));
}
)VX"),
                "-1\n0\n-1\n-1\n1\n1.3.0\n2.0.0\n1.2.4\n"
                "0.9.9 1.0.0-alpha 1.0.0-alpha.1 1.0.0-rc.1 1.0.0\n",
                "ordering follows the semantic version precedence rules");

    require_str(native_test::eval_output(
                    R"VX(fn main() {
  let v = semver_parse("2.5.0");
  println(semver_compare(v, "2.5.0-rc.1"));
  println(semver_format(v));
  println(semver_format("3.0.0+build.7"));
}
)VX"),
                "1\n2.5.0\n3.0.0+build.7\n",
                "a parsed map works anywhere a version string does");

    require(native_test::run_fails(
                "fn main() { semver_compare(\"bad\", \"1.0.0\"); }\n"),
            "semver_compare raises on an invalid version");
    require(native_test::run_fails(
                "fn main() { semver_bump(\"1.0.0\", \"revision\"); }\n"),
            "semver_bump rejects an unknown part");
    require(native_test::run_fails(
                "fn main() { semver_sort(\"not a list\"); }\n"),
            "semver_sort rejects a non list");
    require(native_test::run_fails(
                "fn main() { let m = map(); set(m, \"major\", 1); "
                "set(m, \"minor\", 0); semver_format(m); }\n"),
            "semver_format reports a missing field");
}
