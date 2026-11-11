#include "test_harness.h"

#include "gc/heap/heap.h"
#include "interpreter/vm.h"
#include "lang/lang.h"

#include <sstream>
#include <string>

namespace {

// vibes based engineering
std::int64_t eval_int(const std::string& src, bool gc_stress = false) {
    virex::program p = virex::compile_language(src, "iterationtest");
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
    virex::program p = virex::compile_language(src, "iterationtest");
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

// idk what this does
bool compile_fails(const std::string& src) {
    try {
        (void)virex::compile_language(src, "iterationtest");
    } catch (const std::exception&) {
        return true;
    }
    return false;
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

// just ship it
void test_lang_iteration() {
    using namespace virex;

    require_eq(eval_int(
        "fn main() {\n"
        "  let [a, b] = [3, 4];\n"
        "  return a * 10 + b;\n"
        "}"), 34, "bracket destructuring binds list positions");

    require_eq(eval_int(
        "fn main() {\n"
        "  let (a, b) = [5, 6];\n"
        "  return a * 10 + b;\n"
        "}"), 56, "paren destructuring binds list positions");

    require_eq(eval_int(
        "fn main() {\n"
        "  let [] = [1, 2];\n"
        "  return 7;\n"
        "}"), 7, "empty destructuring ignores the source");

    require_eq(eval_int(
        "fn main() {\n"
        "  let (a, b) = \"hi\";\n"
        "  return a * 1000 + b;\n"
        "}"), 104105, "destructuring a string binds byte values");

    require_eq(eval_int(
        "fn main() {\n"
        "  let [a, b] = [1, 2];\n"
        "  let f = fn () { a += 10; return a + b; };\n"
        "  f();\n"
        "  return a * 100 + b;\n"
        "}"), 1102, "destructured names can be captured and written");

    require_eq(eval_int(
        "fn main() {\n"
        "  let [a, b] = [1, 2];\n"
        "  [a, b] = [b, a];\n"
        "  return a * 10 + b;\n"
        "}"), 21, "destructuring assignment swaps through a temp");

    require_eq(eval_int(
        "fn main() {\n"
        "  let [a, b] = [1, 2];\n"
        "  let c = 0;\n"
        "  let f = fn () { [c, a] = [a, c]; return c; };\n"
        "  let got = f();\n"
        "  return a * 1000 + b * 100 + c * 10 + got;\n"
        "}"), 211, "destructuring assignment writes captured cells");

    require_eq(eval_int(
        "type Point { x, y }\n"
        "fn main() {\n"
        "  let p = Point(3, 4);\n"
        "  let {x, y} = p;\n"
        "  return x * 10 + y;\n"
        "}"), 34, "record destructuring binds fields by name");

    require_eq(eval_int(
        "type Point { x, y }\n"
        "fn main() {\n"
        "  let {x, y} = Point(1, 2);\n"
        "  let f = fn () { x += 10; return x; };\n"
        "  f();\n"
        "  return x * 100 + y;\n"
        "}"), 1102, "record destructured names can be captured");

    require_eq(eval_int(
        "fn main() {\n"
        "  let total = 0;\n"
        "  for (i, v in [10, 20, 30]) { total += i * 100 + v; }\n"
        "  return total;\n"
        "}"), 360, "indexed for in walks list positions");

    require_eq(eval_int(
        "fn main() {\n"
        "  let total = 0;\n"
        "  for i, c in \"AB\" { total += i * 1000 + c; }\n"
        "  return total;\n"
        "}"), 1131, "indexed for in walks string bytes");

    require_str(eval_output(
        "fn main() {\n"
        "  let m = map();\n"
        "  set(m, \"a\", 1);\n"
        "  set(m, \"b\", 2);\n"
        "  for (k, v in m) { print(k); print(v); }\n"
        "}"), "a\n1\nb\n2\n", "map pairs follow insertion order");

    require_eq(eval_int(
        "fn main() {\n"
        "  let fs = [];\n"
        "  for (i, v in [7, 8, 9]) {\n"
        "    push(fs, fn () { return i * 10 + v; });\n"
        "  }\n"
        "  return fs[0]() * 10000 + fs[1]() * 100 + fs[2]();\n"
        "}"), 71829, "pair loop variables get fresh cells each pass");

    require_eq(eval_int(
        "fn main() {\n"
        "  let fs = [];\n"
        "  let m = map();\n"
        "  set(m, 1, 10);\n"
        "  set(m, 2, 20);\n"
        "  for (k, v in m) { push(fs, fn () { return k * 100 + v; }); }\n"
        "  return fs[0]() + fs[1]();\n"
        "}", true), 330, "pair loops survive gc stress");

    require_eq(eval_int(
        "fn main() {\n"
        "  let m = map();\n"
        "  set(m, \"x\", 4);\n"
        "  let out = 0;\n"
        "  for (k, v in m) { if (k == \"x\") { out = v; } }\n"
        "  return out;\n"
        "}"), 4, "map pair keys compare as ordinary values");

    require_eq(eval_int(
        "fn main() {\n"
        "  let out = [];\n"
        "  outer: for (i in range(4)) {\n"
        "    for (j in range(4)) {\n"
        "      if (j == 2) { continue outer; }\n"
        "      if (i == 3) { break outer; }\n"
        "      push(out, i * 10 + j);\n"
        "    }\n"
        "  }\n"
        "  return len(out) * 1000 + out[0] * 100 + out[5];\n"
        "}\n"), 6021, "a labelled break leaves both loops");

    require_eq(eval_int(
        "fn main() {\n"
        "  let n = 0;\n"
        "  again: while (n < 10) {\n"
        "    n += 1;\n"
        "    if (n == 3) { continue again; }\n"
        "    if (n == 6) { break again; }\n"
        "  }\n"
        "  return n;\n"
        "}\n"), 6, "labelled while honours continue and break");

    require_eq(eval_int(
        "fn main() {\n"
        "  let d = 0;\n"
        "  once: do {\n"
        "    d += 1;\n"
        "    if (d < 3) { continue once; }\n"
        "  } while (d < 5);\n"
        "  return d;\n"
        "}\n"), 5, "labelled do while continues at the test");

    require_eq(eval_int(
        "fn main() {\n"
        "  let out = [];\n"
        "  for (i in range(3)) {\n"
        "    for (j in range(3)) {\n"
        "      if (j == 1) { break; }\n"
        "      push(out, i * 10 + j);\n"
        "    }\n"
        "  }\n"
        "  return len(out) * 100 + out[0] * 10 + out[2];\n"
        "}\n"), 320, "an unlabelled break still leaves the inner loop");

    require_eq(eval_int(
        "fn main() {\n"
        "  let fs = [];\n"
        "  rows: for (i, v in [[1, 2], [3, 4]]) {\n"
        "    for (j in v) {\n"
        "      if (j == 3) { break rows; }\n"
        "      push(fs, fn () { return i * 10 + j; });\n"
        "    }\n"
        "  }\n"
        "  return fs[0]() + fs[1]();\n"
        "}\n", true), 3, "labelled loops keep per pass cells under gc stress");

    require(compile_fails(
                "fn main() { break nowhere; }"),
            "break needs a known label");
    require(compile_fails(
                "fn main() { for (i in range(2)) { break nope; } }"),
            "a label must name an active loop");
    require(compile_fails(
                "fn main() { continue nope; }"),
            "continue needs a known label");
    require(compile_fails(
                "fn main() { here: if (1) { } }"),
            "a label must precede a loop");

    require(compile_fails("fn main() { let [1] = []; }"),
            "destructuring needs names");
    require(compile_fails("fn main() { let [a b] = []; }"),
            "destructuring needs commas");
    require(compile_fails("fn main() { let {x y} = 0; }"),
            "record destructuring needs commas");
    require(run_fails("fn main() { let [a, b] = 5; return a + b; }"),
            "destructuring an int fails at run time");
    require(run_fails(
                "type P { x }\n"
                "fn main() { let {x, y} = P(1); return x + y; }"),
            "record destructuring a missing field fails at run time");
}
// trust me bro
// best i could do
