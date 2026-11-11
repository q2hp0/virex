#include "test_harness.h"

#include "gc/heap/heap.h"
#include "interpreter/vm.h"
#include "lang/lang.h"

#include <sstream>
// this is fine probably
#include <string>

namespace {

// vibe check passed
std::int64_t eval_int(const std::string& src) {
    virex::program p = virex::compile_language(src, "matchtest");
    virex::heap h(1 << 20);
    virex::vm_options o;
    o.jit = false;
    o.gc_threshold = 4096;
    virex::vm m(p, h, o);
    virex::value v = m.run();
    require(virex::is_int(v), "expected an int result");
    return virex::int_of(v);
}

std::string eval_output(const std::string& src) {
    virex::program p = virex::compile_language(src, "matchtest");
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

bool compile_fails(const std::string& src) {
    try {
        (void)virex::compile_language(src, "matchtest");
    } catch (const std::exception&) {
        return true;
    }
    return false;
}

}

void test_lang_match() {
    using namespace virex;

    require_eq(eval_int(
        "fn classify(n) {\n"
        "  match (n) {\n"
        "    case 0: { return 10; }\n"
        "    case 1, 2, 3: { return 20; }\n"
        "    case 10: { return 30; }\n"
        "    default: { return 40; }\n"
        "  }\n"
        "  return 0;\n"
        "}\n"
        "fn main() {\n"
        "  return classify(0) + classify(2) + classify(10) + classify(9);\n"
        "}"), 100, "match picks one body per value");

    require_str(eval_output(
        "fn main() {\n"
        "  let x = 2;\n"
        "  match (x) {\n"
        "    case 1: { print(\"one\"); }\n"
        "    case 2: { print(\"two\"); }\n"
        "    case 3: { print(\"three\"); }\n"
        "  }\n"
        "  match (x) {\n"
        "    case 1: { print(\"no\"); }\n"
        "  }\n"
        "}"), "two\n", "no case body runs without a match");

    require_str(eval_output(
        "fn main() {\n"
        "  let s = \"b\";\n"
        "  match (s) {\n"
        "    case \"a\": { print(\"alpha\"); }\n"
        "    case \"b\": { print(\"beta\"); }\n"
        "    default: { print(\"other\"); }\n"
        "  }\n"
        "}"), "beta\n", "match compares strings");

    require_eq(eval_int(
        "fn main() {\n"
        "  let n = 5;\n"
        "  match (n) {\n"
        "    case 5: {\n"
        "      match (n - 4) {\n"
        "        case 1: { return 42; }\n"
        "        default: { return 1; }\n"
        "      }\n"
        "    }\n"
        "    default: { return 0; }\n"
        "  }\n"
        "  return 7;\n"
        "}"), 42, "match nests");

    require_eq(eval_int(
        "fn main() {\n"
        "  let total = 0;\n"
        "  for (i, v in [1, 2, 3, 4, 5]) {\n"
        "    match (v) {\n"
        "      case 2: { continue; }\n"
        "      case 4: { break; }\n"
        "      default: { total += v; }\n"
        "    }\n"
        "  }\n"
        "  return total;\n"
        "}"), 4, "continue and break inside a match target the loop");

    require_eq(eval_int(
        "fn main() {\n"
        "  let n = 0;\n"
        "  let next = fn () { n += 1; return n; };\n"
        "  match (next()) {\n"
        "    case 1: { }\n"
        "    default: { }\n"
        "  }\n"
        "  return n;\n"
        "}"), 1, "the match value is evaluated once");

    require_eq(eval_int(
        "fn main() {\n"
        "  match (1) { }\n"
        "  return 9;\n"
        "}"), 9, "an empty match is a no op");

    require(compile_fails(
                "fn main() { match (1) { default: { } case 1: { } } }"),
            "default must come last");
    require(compile_fails(
                "fn main() { match (1) { case 1 { } } }"),
            "case needs a colon");
}
// gonna fix later
