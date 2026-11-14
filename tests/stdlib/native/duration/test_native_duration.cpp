#include "test_harness.h"

#include "stdlib/native/eval.h"

void test_native_duration() {
    require_str(native_test::eval_output(
                    R"VX(fn main() {
  println(duration_parse("1h30m"));
  println(duration_parse_iso("PT1H30M"));
  println(duration_parse("2d 3h 4m 5s 250ms"));
  println(duration_parse_iso("P1DT2H3M4.5S"));
  println(duration_parse("-500ms"));
  println(duration_parse("+2w"));
  println(duration_format(5400000));
  println(duration_format(0));
  println(duration_format(-500));
  println(duration_format(183845250));
  println(duration_iso(5400000));
  println(duration_iso(86400000));
  println(duration_iso(1500));
  println(duration_iso(0));
  println(duration_iso(-90061000));
}
)VX"),
                "5400000\n5400000\n183845250\n93784500\n-500\n1209600000\n"
                "1h 30m\n0s\n-500ms\n2d 3h 4m 5s 250ms\n"
                "PT1H30M\nP1D\nPT1.5S\nPT0S\n-P1DT1H1M1S\n",
                "short and iso durations parse and format symmetrically");

    require_str(native_test::eval_output(
                    R"VX(fn main() {
  let parts = duration_parts(183845250);
  println(get(parts, "negative"));
  println(get(parts, "days"));
  println(get(parts, "hours"));
  println(get(parts, "minutes"));
  println(get(parts, "seconds"));
  println(get(parts, "milliseconds"));
  println(get(parts, "total_ms"));
  let back = duration_parts(-500);
  println(get(back, "negative"));
  println(get(back, "milliseconds"));
  println(get(back, "total_ms"));
}
)VX"),
                "0\n2\n3\n4\n5\n250\n183845250\n1\n500\n-500\n",
                "parts split the value and keep the original total");

    require(native_test::run_fails("fn main() { duration_parse(\"\"); }\n"),
            "duration_parse rejects an empty string");
    require(native_test::run_fails("fn main() { duration_parse(\"10\"); }\n"),
            "duration_parse requires a unit");
    require(native_test::run_fails("fn main() { duration_parse(\"2x\"); }\n"),
            "duration_parse rejects an unknown unit");
    require(native_test::run_fails(
                "fn main() { duration_parse_iso(\"P1Y\"); }\n"),
            "calendar years are rejected instead of approximated");
    require(native_test::run_fails(
                "fn main() { duration_parse_iso(\"P1M\"); }\n"),
            "calendar months are rejected instead of approximated");
    require(native_test::run_fails(
                "fn main() { duration_parse_iso(\"P\"); }\n"),
            "an iso duration needs at least one component");
    require(native_test::run_fails(
                "fn main() { duration_parse_iso(\"PT\"); }\n"),
            "an iso time marker needs a time part");
    require(native_test::run_fails(
                "fn main() { duration_parse_iso(\"PT1.5S2S\"); }\n"),
            "a fraction must end the iso duration");
    require(native_test::run_fails(
                "fn main() { duration_format(\"not an int\"); }\n"),
            "duration_format expects an int");
}
