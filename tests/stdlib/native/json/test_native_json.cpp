#include "test_harness.h"

#include "gc/heap/heap.h"
#include "interpreter/vm.h"
#include "lang/lang.h"

#include <sstream>
#include <string>

namespace {

// gg
std::string eval_output(const std::string& src) {
    virex::program p = virex::compile_language(src, "jsontest");
    virex::heap h(1 << 20);
    std::ostringstream out;
    virex::vm_options o;
    o.jit = false;
    o.gc_threshold = 4096;
    o.out = &out;
    virex::vm m(p, h, o);
    m.run();
    return out.str();
}

std::int64_t eval_int(const std::string& src, bool gc_stress = false) {
    virex::program p = virex::compile_language(src, "jsontest");
    virex::heap h(1 << 20);
    virex::vm_options o;
    o.jit = false;
    o.gc_threshold = 4096;
    o.gc_stress = gc_stress;
    virex::vm m(p, h, o);
    virex::value v = m.run();
    require(virex::is_int(v), "expected an int result");
    return virex::int_of(v);
}

// nothing to see here
bool run_fails(const std::string& src) {
    try {
        (void)eval_int(src);
    } catch (const std::exception&) {
        return true;
    }
    return false;
}

std::string quote(const std::string& text) {
    std::string out = "\"";
    for (char c : text) {
        if (c == '\\' || c == '"') {
            out += '\\';
        }
        out += c;
    }
    out += '"';
    return out;
}

} // namespace

// works dont ask
void test_native_json() {
    require_str(eval_output(
        "fn main() {\n"
        "  print(json_decode(\"null\"));\n"
        "  print(json_decode(\"true\"));\n"
        "  print(json_decode(\"false\"));\n"
        "  print(json_decode(\"42\"));\n"
        "  print(json_decode(\"-7\"));\n"
        "  print(json_decode(\"3.5\"));\n"
        "  print(json_decode(\"1e3\"));\n"
        "}\n"),
        "null\n1\n0\n42\n-7\n3.5\n1000.0\n",
        "json_decode reads scalars");

    require_str(eval_output(
        "fn main() {\n"
        "  print(json_decode(\"\\\"hi\\\\nthere\\\"\"));\n"
        "  print(json_decode(\"\\\"\\\\u0041\\\\u00e9\\\\ud83d\\\\ude00\\\"\"));\n"
        "  print(json_decode(\"\\\"a\\\\/b\\\\\\\\c\\\\\\\"d\\\"\"));\n"
        "}\n"),
        "hi\nthere\nAé😀\na/b\\c\"d\n",
        "json_decode unescapes text and unicode");

    require_str(eval_output(
        "fn main() {\n"
        "  print(json_decode(\"[1, 2, [3, 4]]\"));\n"
        "  let m = json_decode(\"{\\\"a\\\": 1, \\\"b\\\": [true, null]}\");\n"
        "  print(get(m, \"a\"));\n"
        "  print(get(m, \"b\"));\n"
        "}\n"),
        "[1, 2, [3, 4]]\n1\n[1, null]\n",
        "json_decode builds lists and maps");

    require_str(eval_output(
        "type P { name, age, tags }\n"
        "fn main() {\n"
        "  print(json_encode([1, \"two\", 3.5, null, true]));\n"
        "  let m = map();\n"
        "  set(m, \"a\", 1);\n"
        "  set(m, \"b\", [true, null]);\n"
        "  print(json_encode(m));\n"
        "  print(json_encode(P(\"ada\", 36, [\"x\", \"y\"])));\n"
        "}\n"),
        "[1,\"two\",3.5,null,1]\n"
        "{\"a\":1,\"b\":[1,null]}\n"
        "{\"name\":\"ada\",\"age\":36,\"tags\":[\"x\",\"y\"]}\n",
        "json_encode writes lists, maps, and records");

    require_str(eval_output(
        "fn main() {\n"
        "  print(json_encode(\"a\\\"b\\\\c\\nd\\te\"));\n"
        "  print(json_encode(\"\\x01\"));\n"
        "}\n"),
        "\"a\\\"b\\\\c\\nd\\te\"\n\"\\u0001\"\n",
        "json_encode escapes control characters");

    require_eq(eval_int(
        "fn main() {\n"
        "  let text = \"{\\\"xs\\\": [1, 2, 3], \\\"name\\\": \\\"v\\\"}\";\n"
        "  let back = json_decode(json_encode(json_decode(text)));\n"
        "  return len(get(back, \"xs\")) * 10 + len(get(back, \"name\"));\n"
        "}\n"),
        31, "json survives a decode and encode roundtrip");

    require_eq(eval_int(
        "fn main() {\n"
        "  let total = 0;\n"
        "  for (i in range(50)) {\n"
        "    let m = json_decode(\"{\\\"v\\\": [1, 2, 3]}\");\n"
        "    total += sum(get(m, \"v\"));\n"
        "  }\n"
        "  return total;\n"
        "}\n", true),
        300, "json survives gc stress");

    require(run_fails("fn main() { return json_decode(\"\"); }\n"),
            "empty input is rejected");
    require(run_fails("fn main() { return json_decode(\"[1,]\"); }\n"),
            "trailing array comma is rejected");
    require(run_fails("fn main() { return json_decode(\"{\\\"a\\\":}\"); }\n"),
            "missing object value is rejected");
    require(run_fails("fn main() { return json_decode(\"\\\"abc\"); }\n"),
            "unterminated strings are rejected");
    require(run_fails("fn main() { return json_decode(\"{1: 2}\"); }\n"),
            "object keys must be strings");
    require(run_fails("fn main() { return json_decode(\"01\"); }\n"),
            "leading zeros are rejected");
    require(run_fails("fn main() { return json_decode(\"1e\"); }\n"),
            "bad exponents are rejected");
    require(run_fails("fn main() { return json_decode(\"nul\"); }\n"),
            "bad literals are rejected");
    require(run_fails("fn main() { return json_decode(\"[1] x\"); }\n"),
            "trailing text is rejected");
    require(run_fails(
                "fn main() { return json_decode(\"\\\"\\\\ud800\\\"\"); }\n"),
            "lone high surrogates are rejected");
    require(run_fails(
                "fn main() { return json_decode(\"\\\"\\\\udc00\\\"\"); }\n"),
            "lone low surrogates are rejected");
    require(run_fails("fn main() { return json_decode(1); }\n"),
            "json_decode expects a string");

    std::string deep_json = "fn main() { print(len(json_decode(" +
                            quote(std::string(300, '[') + std::string(300, ']')) +
                            "))); }\n";
    require(run_fails(deep_json), "deeply nested json is rejected");

    require(run_fails(
                "fn main() {\n"
                "  let a = [];\n"
                "  for (i in range(300)) { a = [a]; }\n"
                "  return len(json_encode(a));\n"
                "}\n"),
            "deeply nested values are rejected");

    std::string wide =
        "fn main() {\n"
        "  let a = [];\n"
        "  for (i in range(300)) { a = [[]]; }\n"
        "  return len(json_encode([[], [], [[]]]));\n"
        "}\n";
    require_eq(eval_int(wide), 12, "empty containers do not consume depth");

    require(run_fails(
                "fn main() {\n"
                "  let a = [];\n"
                "  push(a, a);\n"
                "  return len(json_encode(a));\n"
                "}\n"),
            "cycles are rejected");

    require(run_fails(
                "fn main() {\n"
                "  let m = map();\n"
                "  set(m, 1, \"x\");\n"
                "  return len(json_encode(m));\n"
                "}\n"),
            "only string map keys can be encoded");

    require(run_fails(
                "fn main() {\n"
                "  let x = 0.0;\n"
                "  return len(json_encode([x / 0.0]));\n"
                "}\n"),
            "non finite reals cannot be encoded");
}
// i gave up here
// idk what this does
