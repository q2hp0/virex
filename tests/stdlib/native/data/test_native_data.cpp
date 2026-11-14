#include "test_harness.h"

#include "stdlib/native/eval.h"

void test_native_data() {
    require_str(
        native_test::eval_output(
            R"VX(fn main() {
  let rows = csv_parse("name,note\nada,\"likes, commas\"\n");
  println(len(rows));
  println(rows[1][1]);
  println(csv_build(rows));
  let recs = csv_records(rows);
  println(get(recs[0], "name"));
  println(get(recs[0], "note"));
  println(csv_from_records(recs, ["name", "note"]));
  let semi = csv_parse("a;b\n1;2\n", ";");
  println(semi[1][1]);
}
)VX"),
        "2\nlikes, commas\nname,note\nada,\"likes, commas\"\nada\n"
        "likes, commas\nname,note\nada,\"likes, commas\"\n2\n",
        "csv parsing, records and building round trip");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  let rows = csv_parse(\"a,b\\n1\\n\");\n"
                   "  let recs = csv_records(rows);\n"
                   "  return len(rows) == 2 && rows[1][0] == \"1\" &&\n"
                   "         get(recs[0], \"b\") == \"\";\n"
                   "}\n"),
               1, "csv_records fills missing cells with empty text");

    require_str(
        native_test::eval_output(
            R"VX(fn main() {
  let cfg = ini_parse("; comment\nname = demo\n\n[net]\nhost = localhost\nport = 8080\n[net]\nport = 9090\n");
  println(ini_get(cfg, "", "name"));
  println(ini_get(cfg, "net", "port"));
  println(ini_get(cfg, "net", "missing", "fallback"));
  print(ini_build(cfg));
}
)VX"),
        "demo\n9090\nfallback\nname = demo\n\n[net]\nhost = localhost\n"
        "port = 9090\n\n",
        "ini merges repeated sections and keeps the last value");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  let cfg = ini_parse(\"[a]\\nk = 'quoted value'\\n\");\n"
                   "  return ini_get(cfg, \"a\", \"k\") == \"quoted value\";\n"
                   "}\n"),
               1, "ini strips matching quotes from values");

    require(native_test::run_fails(
                "fn main() { csv_parse(\"a,\\\"open\\n\"); }\n"),
            "csv rejects an unterminated quote");
    require(native_test::run_fails("fn main() { ini_parse(\"[broken\\n\"); }\n"),
            "ini rejects a section without a closing bracket");
    require(native_test::run_fails(
                "fn main() { csv_parse(\"a,b\", \"long\"); }\n"),
            "csv rejects a multi character delimiter");
}
