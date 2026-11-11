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
}
