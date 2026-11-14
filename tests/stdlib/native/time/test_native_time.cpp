#include "test_harness.h"

#include "stdlib/native/eval.h"

void test_native_time() {
    require_str(native_test::eval_output(
                    R"VX(fn main() {
  println(time_iso(0));
  println(time_format(0, "%Y-%m-%d %A"));
  println(time_iso(1700000000));
  println(time_parse_iso("2023-11-14T22:13:20Z"));
  println(time_parse("2024-02-29", "%Y-%m-%d"));
}
)VX"),
                "1970-01-01T00:00:00Z\n1970-01-01 Thursday\n"
                "2023-11-14T22:13:20Z\n1700000000\n1709164800\n",
                "iso formatting and parsing agree across known instants");

    require_str(native_test::eval_output(
                    R"VX(fn main() {
  let parts = time_parts(86400);
  println(get(parts, "year"));
  println(get(parts, "month"));
  println(get(parts, "day"));
  println(get(parts, "weekday"));
  println(get(parts, "yearday"));
  let built = map();
  set(built, "year", 2023);
  set(built, "month", 11);
  set(built, "day", 14);
  set(built, "hour", 22);
  set(built, "minute", 13);
  set(built, "second", 20);
  println(time_from_parts(built));
}
)VX"),
                "1970\n1\n2\n5\n1\n1700000000\n",
                "calendar parts and reconstruction use the same fields");

    require_str(native_test::eval_output(
                    R"VX(fn main() {
  println(time_days_in_month(2024, 2));
  println(time_days_in_month(2023, 2));
  println(time_leap(2000));
  println(time_leap(1900));
  println(time_add_seconds(0, 86400));
  println(time_parse("not a date", "%Y-%m-%d") == null);
  println(time_parse_iso("2024-02-30"));
}
)VX"),
                "29\n28\n1\n0\n86400\n1\nnull\n",
                "leap rules and rejected dates match the calendar");

    require(native_test::run_fails(
                "fn main() { let m = map(); set(m, \"year\", 2024); "
                "set(m, \"month\", 13); set(m, \"day\", 1); "
                "time_from_parts(m); }\n"),
            "time_from_parts rejects a month outside one to twelve");
    require(native_test::run_fails(
                "fn main() { let m = map(); set(m, \"year\", 2023); "
                "set(m, \"month\", 2); set(m, \"day\", 29); "
                "time_from_parts(m); }\n"),
            "time_from_parts rejects a day that the month does not have");
    require(native_test::run_fails(
                "fn main() { time_days_in_month(2024, 0); }\n"),
            "time_days_in_month rejects month zero");
}
