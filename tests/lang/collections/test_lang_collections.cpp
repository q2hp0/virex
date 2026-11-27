#include "test_harness.h"

#include "gc/heap/heap.h"
#include "interpreter/vm.h"
#include "lang/lang.h"

#include <sstream>
#include <string>

namespace {

std::int64_t eval_int(const std::string& src, bool gc_stress = false) {
    virex::program p = virex::compile_language(src, "collectiontest");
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
    virex::program p = virex::compile_language(src, "collectiontest");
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
        (void)virex::compile_language(src, "collectiontest");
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

void test_lang_collections() {
    using namespace virex;

    require_str(eval_output(
        "fn main() { print(range(5)); }\n"),
        "[0, 1, 2, 3, 4]\n", "range with one bound starts at zero");

    require_str(eval_output(
        "fn main() { print(range(2, 5)); }\n"),
        "[2, 3, 4]\n", "range takes a start and an end");

    require_str(eval_output(
        "fn main() { print(range(0, 10, 3)); }\n"),
        "[0, 3, 6, 9]\n", "range takes a step and stops before the end");

    require_str(eval_output(
        "fn main() { print(range(5, 1, -1)); }\n"),
        "[5, 4, 3, 2]\n", "range walks down with a negative step");

    require_str(eval_output(
        "fn main() { print(range(3, 3)); }\n"),
        "[]\n", "an empty range is an empty list");

    require_str(eval_output(
        "fn main() { print(range(5, 1)); }\n"),
        "[]\n", "a positive step past the end stays empty");

    require_eq(eval_int(
        "fn main() {\n"
        "  let total = 0;\n"
        "  for (i in range(1, 5)) { total += i; }\n"
        "  return total;\n"
        "}\n"), 10, "range drives for in");

    require_eq(eval_int(
        "fn main() {\n"
        "  let total = 0;\n"
        "  for (i, v in range(3)) { total += i * 10 + v; }\n"
        "  return total;\n"
        "}\n"), 33, "range works with indexed for in");

    require_eq(eval_int(
        "fn main() { return len(range(0, 100, 7)); }\n"),
        15, "range length rounds up");

    require_eq(eval_int(
        "fn main() {\n"
        "  let r = range;\n"
        "  return len(r(1, 4));\n"
        "}\n"), 3, "range is a first class value");

    require_eq(eval_int(
        "fn main() {\n"
        "  let xs = slice([10, 20, 30, 40], 1, 3);\n"
        "  xs[0] = 99;\n"
        "  return len(xs) * 1000 + xs[0] * 10 + xs[1];\n"
        "}\n"), 3020, "list slice returns an independent copy");

    require_str(eval_output(
        "fn main() { print(slice([1, 2, 3], 0, 0)); }\n"),
        "[]\n", "an empty list slice is empty");

    require_str(eval_output(
        "fn main() { print(slice([1, 2, 3], 1, 3)); }\n"),
        "[2, 3]\n", "list slice keeps order");

    require_str(eval_output(
        "fn main() { print(slice(\"abcdef\", 1, 4)); }\n"),
        "bcd\n", "string slice still works");

    require_str(eval_output(
        "fn main() {\n"
        "  let xs = [10, 20, 30, 40];\n"
        "  print(xs[1:3]);\n"
        "  print(xs[:2]);\n"
        "  print(xs[2:]);\n"
        "  print(xs[:]);\n"
        "}\n"),
        "[20, 30]\n[10, 20]\n[30, 40]\n[10, 20, 30, 40]\n",
        "slice syntax defaults missing bounds to zero and length");

    require_str(eval_output(
        "fn main() {\n"
        "  let s = \"abcdef\";\n"
        "  let a = 1;\n"
        "  let b = 4;\n"
        "  print(s[a:b]);\n"
        "  print(s[a > 0 ? 1 : 2 : 3]);\n"
        "  print(s[1:][1:]);\n"
        "}\n"),
        "bcd\nbc\ncdef\n", "slice syntax accepts expressions and chains");

    require_str(eval_output(
        "fn make() { print(\"make\"); return [1, 2, 3, 4]; }\n"
        "fn main() {\n"
        "  let middle = make()[1:3];\n"
        "  print(middle);\n"
        "  middle[0] = 99;\n"
        "  print(middle);\n"
        "}\n"),
        "make\n[2, 3]\n[99, 3]\n",
        "slice syntax evaluates the container once and returns a copy");

    require_str(eval_output(
        "fn main() {\n"
        "  let xs = [10, 20, 30];\n"
        "  let a = 1;\n"
        "  print(xs[a > 0 ? 1 : 2]);\n"
        "}\n"),
        "20\n", "a ternary colon does not turn a plain index into a slice");

    require_str(eval_output(
        "fn main() {\n"
        "  let a = [1, 2];\n"
        "  let b = [3, 4];\n"
        "  let c = concat(a, b);\n"
        "  c[0] = 99;\n"
        "  print(a);\n"
        "  print(c);\n"
        "}\n"), "[1, 2]\n[99, 2, 3, 4]\n", "concat returns a fresh list");

    require_str(eval_output(
        "fn main() {\n"
        "  let a = [1, 2];\n"
        "  extend(a, [3, 4]);\n"
        "  extend(a, a);\n"
        "  print(a);\n"
        "}\n"),
        "[1, 2, 3, 4, 1, 2, 3, 4]\n",
        "extend appends and handles a list appended to itself");

    require_str(eval_output(
        "fn main() { print(unique([1, 2, 1, \"a\", \"a\", 2, 3.0, 3])); }\n"),
        "[1, 2, \"a\", 3.0]\n", "unique keeps first occurrences");

    require_str(eval_output(
        "fn main() { print(flatten([1, [2, 3], [], 4, [5]])); }\n"),
        "[1, 2, 3, 4, 5]\n", "flatten joins one level");

    require_str(eval_output(
        "fn main() { print(zip([1, 2, 3], [\"a\", \"b\"])); }\n"),
        "[[1, \"a\"], [2, \"b\"]]\n", "zip stops at the shorter list");

    require_eq(eval_int(
        "fn main() { return sum(range(1, 101)); }\n"),
        5050, "sum adds a list");

    require_str(eval_output(
        "fn main() { print(sum([1, 2.5])); print(sum([])); }\n"),
        "3.5\n0\n", "sum promotes reals and handles empty lists");

    require_str(eval_output(
        "fn main() {\n"
        "  print(deep_equal([1, [2, 3]], [1, [2, 3]]));\n"
        "  print(deep_equal([1, 2], [2, 1]));\n"
        "  print(deep_equal([1, 2], [1, 2, 3]));\n"
        "  print(deep_equal(1, 1.0));\n"
        "  print(deep_equal(\"ab\", \"ab\"));\n"
        "  print(deep_equal([1, 2], [1, 2]));\n"
        "}\n"),
        "1\n0\n0\n1\n1\n1\n", "deep_equal compares list contents");

    require_str(eval_output(
        "type P { x, y }\n"
        "type Q { x, y }\n"
        "fn main() {\n"
        "  print(deep_equal(P(1, [2]), P(1, [2])));\n"
        "  print(deep_equal(P(1, [2]), P(2, [2])));\n"
        "  print(deep_equal(P(1, 2), Q(1, 2)));\n"
        "}\n"),
        "1\n0\n0\n", "deep_equal compares records by type and fields");

    require_str(eval_output(
        "fn main() {\n"
        "  let a = map();\n"
        "  set(a, \"x\", [1, 2]);\n"
        "  set(a, \"y\", 3);\n"
        "  let b = map();\n"
        "  set(b, \"y\", 3);\n"
        "  set(b, \"x\", [1, 2]);\n"
        "  print(deep_equal(a, b));\n"
        "  set(b, \"x\", [1, 3]);\n"
        "  print(deep_equal(a, b));\n"
        "}\n"),
        "1\n0\n", "deep_equal compares maps without insertion order");

    require_eq(eval_int(
        "fn main() {\n"
        "  let a = [];\n"
        "  push(a, a);\n"
        "  let b = [];\n"
        "  push(b, b);\n"
        "  let c = [];\n"
        "  push(c, []);\n"
        "  return deep_equal(a, b) * 10 + deep_equal(a, c);\n"
        "}\n"), 10, "deep_equal handles cycles");

    require(run_fails(
                "fn main() {\n"
                "  let a = [];\n"
                "  let b = [];\n"
                "  for (i in range(300)) { a = [a]; b = [b]; }\n"
                "  return deep_equal(a, b);\n"
                "}\n"),
            "deep_equal rejects absurd nesting");

    require_eq(eval_int(
        "fn main() {\n"
        "  let total = 0;\n"
        "  for (i in range(50)) {\n"
        "    total += deep_equal([i, [i + 1]], [i, [i + 1]]);\n"
        "  }\n"
        "  return total;\n"
        "}\n", true), 50, "deep_equal survives gc stress");

    require_eq(eval_int(
        "fn main() {\n"
        "  let total = 0;\n"
        "  for (i, v in range(50)) { total += sum(flatten([[v]])); }\n"
        "  return total;\n"
        "}\n", true), 1225, "collection helpers survive gc stress");

    require_eq(eval_int(
        "fn main() {\n"
        "  let total = 0;\n"
        "  for (i, v in range(0, 6)) { total += v in [1, 4]; }\n"
        "  return total;\n"
        "}\n", true), 2, "ranges and membership survive gc stress");

    require_eq(eval_int(
        "fn main() { return len(range(4611686018427387901, 4611686018427387903)); }\n"),
        2, "range handles large positive bounds");
    require_eq(eval_int(
        "fn main() { return len(range(-4611686018427387901, -4611686018427387903, -1)); }\n"),
        2, "range handles large negative bounds");

    require(compile_fails("fn main() { return len(range()); }"),
            "range needs at least one argument");
    require(compile_fails("fn main() { return len(range(1, 2, 3, 4)); }"),
            "range takes at most three arguments");
    require(run_fails("fn main() { return len(range(0, 10, 0)); }"),
            "a zero range step fails at run time");
    require(run_fails("fn main() { return len(range(0, 5000000000)); }"),
            "an oversized range is rejected");
    require(run_fails("fn main() { return len(slice(5, 0, 1)); }"),
            "slice rejects a non container");
    require(run_fails("fn main() { return len(slice([1, 2], 0, 3)); }"),
            "list slice rejects an out of range end");
    require(run_fails("fn main() { return len(concat(1, [])); }"),
            "concat expects lists");
    require(run_fails("fn main() { return len(extend([], 1)); }"),
            "extend expects lists");
    require(run_fails("fn main() { return len(unique(1)); }"),
            "unique expects a list");
    require(run_fails("fn main() { return sum([1, \"x\"]); }"),
            "sum expects numbers");
    require(run_fails("fn main() { return len(zip([], 1)); }"),
            "zip expects lists");
}
