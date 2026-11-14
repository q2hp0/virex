#include "test_harness.h"

#include "stdlib/native/eval.h"

void test_native_uuid() {
    require_str(native_test::eval_output(
                    R"VX(fn main() {
  let id = "550e8400-e29b-41d4-a716-446655440000";
  println(uuid_valid(id));
  println(uuid_valid("550e8400e29b41d4a716446655440000"));
  println(uuid_valid("not a uuid"));
  let parsed = uuid_parse(id);
  println(get(parsed, "text"));
  println(get(parsed, "version"));
  println(get(parsed, "variant"));
  println(get(parsed, "nil"));
  println(len(get(parsed, "bytes")));
  println(uuid_version(id));
  println(uuid_variant(id));
  println(uuid_normalize("{550E8400E29B41D4A716446655440000}"));
}
)VX"),
                "1\n1\n0\n550e8400-e29b-41d4-a716-446655440000\n4\nrfc4122\n0\n"
                "16\n4\nrfc4122\n550e8400-e29b-41d4-a716-446655440000\n",
                "versions, variants and canonical text come from the bytes");

    require_str(native_test::eval_output(
                    R"VX(fn main() {
  let nil = uuid_parse(uuid_nil());
  println(get(nil, "version"));
  println(get(nil, "nil"));
  println(get(nil, "variant"));
  let microsoft = uuid_parse("00000000-0000-0000-c000-000000000000");
  println(get(microsoft, "variant"));
  let future = uuid_parse("00000000-0000-0000-e000-000000000000");
  println(get(future, "variant"));
  let ncs = uuid_parse("00000000-0000-0000-0000-000000000000");
  println(get(ncs, "variant"));
  let raw = uuid_to_bytes("550e8400-e29b-41d4-a716-446655440000");
  println(len(raw));
  println(uuid_from_bytes(raw));
}
)VX"),
                "0\n1\nncs\nmicrosoft\nfuture\nncs\n16\n"
                "550e8400-e29b-41d4-a716-446655440000\n",
                "the nil and alternate variant bit patterns are reported");

    require_str(native_test::eval_output(
                    R"VX(fn main() {
  println(uuid_parse("nope") == null);
  println(uuid_valid("550e8400-e29b-41d4-a716-44665544000"));
  println(uuid_valid("550e8400-e29b-41d4-a716-4466554400000"));
}
)VX"),
                "1\n0\n0\n",
                "parse returns null and validation rejects wrong lengths");

    require(native_test::run_fails(
                "fn main() { uuid_version(\"nope\"); }\n"),
            "uuid_version raises on invalid text");
    require(native_test::run_fails(
                "fn main() { uuid_normalize(\"nope\"); }\n"),
            "uuid_normalize raises on invalid text");
    require(native_test::run_fails(
                "fn main() { uuid_to_bytes(\"nope\"); }\n"),
            "uuid_to_bytes raises on invalid text");
    require(native_test::run_fails(
                "fn main() { uuid_from_bytes(\"short\"); }\n"),
            "uuid_from_bytes needs exactly sixteen bytes");
}
