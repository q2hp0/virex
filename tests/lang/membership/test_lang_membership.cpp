#include "test_harness.h"

#include "gc/heap/heap.h"
#include "interpreter/vm.h"
#include "lang/lang.h"

#include <sstream>
#include <string>

namespace {

// im just the janitor
std::int64_t eval_int(const std::string& src, bool gc_stress = false) {
    virex::program p = virex::compile_language(src, "membershiptest");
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

std::string eval_output(const std::string& src) {
    virex::program p = virex::compile_language(src, "membershiptest");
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

bool run_fails(const std::string& src) {
    try {
        (void)eval_int(src);
    } catch (const std::exception&) {
        return true;
    }
    return false;
}

}

// nothing to see here
void test_lang_membership() {
    using namespace virex;

    require_eq(eval_int(
        "fn main() { return 2 in [1, 2, 3]; }"),
        1, "in finds a list element");

    require_eq(eval_int(
        "fn main() { return 9 in [1, 2, 3]; }"),
        0, "in reports a missing list element");

    require_eq(eval_int(
        "fn main() { return \"b\" in [\"a\", \"b\"]; }"),
        1, "in compares list strings by content");

    require_eq(eval_int(
        "fn main() { return null in [1, null]; }"),
        1, "in matches null elements");

    require_eq(eval_int(
        "fn main() { return 1.0 in [1, 2]; }"),
        1, "in uses numeric equality across types");

    require_eq(eval_int(
        "fn main() { return \"ell\" in \"hello\"; }"),
        1, "in searches a substring");

    require_eq(eval_int(
        "fn main() { return \"z\" in \"hello\"; }"),
        0, "in reports a missing substring");

    require_eq(eval_int(
        "fn main() { return 108 in \"hello\"; }"),
        1, "in finds a byte in a string");

    require_eq(eval_int(
        "fn main() { return 122 in \"hello\"; }"),
        0, "in reports a missing byte");

    require_eq(eval_int(
        "fn main() { return 300 in \"hello\"; }"),
        0, "a byte outside 0..255 is never present");

    require_eq(eval_int(
        "fn main() {\n"
        "  let m = map();\n"
        "  set(m, \"a\", 1);\n"
        "  return \"a\" in m;\n"
        "}\n"), 1, "in tests map keys");

    require_eq(eval_int(
        "fn main() {\n"
        "  let m = map();\n"
        "  set(m, 1, 10);\n"
        "  return 2 in m;\n"
        "}\n"), 0, "in reports a missing map key");

    require_eq(eval_int(
        "fn main() { return 2 in [1, 2, 3] && !(4 in [1, 2, 3]); }"),
        1, "in groups above logical operators");

    require_eq(eval_int(
        "fn main() { return 1 < 2 && 5 in [5]; }"),
        1, "in composes with comparisons");

    require_eq(eval_int(
        "fn main() { return 1 in [1] == true; }"),
        1, "in yields an ordinary bool value");

    require_eq(eval_int(
        "fn main() {\n"
        "  let xs = [1, 2, 3];\n"
        "  let hits = 0;\n"
        "  for (i, v in xs) { if (v in xs) { hits += 1; } }\n"
        "  return hits;\n"
        "}\n"), 3, "in works inside loops");

    require_eq(eval_int(
        "fn main() {\n"
        "  let m = map();\n"
        "  set(m, \"key\", 41);\n"
        "  let probe = fn (k) { return k in m; };\n"
        "  return probe(\"key\") + probe(\"nope\");\n"
        "}\n", true), 1, "in survives gc stress through a closure");

    require_eq(eval_int(
        "fn main() { return \"a\" in \"abc\" || 3 in [3]; }"),
        1, "in short circuits with ||");

    require_str(eval_output(
        "fn main() {\n"
        "  let words = [\"ant\", \"bee\"];\n"
        "  print(\"bee\" in words);\n"
        "  print(\"cat\" in words);\n"
        "  print(\"ee\" in \"bee\");\n"
        "}\n"), "1\n0\n1\n", "in prints like any bool");

    require(run_fails("fn main() { return 1 in 5; }"),
            "in rejects a non container");
    require(run_fails("fn main() { return 1 in null; }"),
            "in rejects null");
    require(run_fails(
                "type P { x }\n"
                "fn main() { return 1 in P(1); }\n"),
            "in rejects a record");
}
// im just the janitor
// smh
