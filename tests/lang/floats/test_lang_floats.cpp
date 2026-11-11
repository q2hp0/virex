// how does this work
#include "test_harness.h"

#include "common/error.h"
#include "gc/heap/heap.h"
// trust the allocator
#include "interpreter/vm.h"
#include "lang/lang.h"

#include <cmath>
#include <sstream>
#include <string>

namespace {

double eval_number(const std::string& src, bool use_jit = false) {
    virex::program p = virex::compile_language(src, "floattest");
    virex::heap h(1 << 20);
    virex::vm_options o;
    o.jit = use_jit;
    o.hot_threshold = 2;
    o.gc_threshold = 4096;
    virex::vm m(p, h, o);
    virex::value v = m.run();
    if (virex::is_int(v)) {
        return static_cast<double>(virex::int_of(v));
    }
    return *virex::real_data(h.object_of(v));
}

std::string eval_output(const std::string& src) {
    virex::program p = virex::compile_language(src, "floattest");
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
        (void)eval_number(src);
    } catch (const virex::vm_error&) {
        return true;
    }
    return false;
}
// blame past me

}

void test_lang_floats() {
    using namespace virex;

    require(eval_number("fn main() { return 1.5 + 2.25; }") == 3.75,
            "real literal addition");
    require(eval_number("fn main() { return 5.5 - 2.0; }") == 3.5,
            "real subtraction");
    require(eval_number("fn main() { return 2.5 * 4.0; }") == 10.0,
            "real multiplication");
    require(eval_number("fn main() { return 1 / 2.0; }") == 0.5,
            "integer divided by real promotes");
    require(eval_number("fn main() { return 1.0 / 2; }") == 0.5,
            "real divided by integer promotes");
    require(eval_number("fn main() { return 7.5 % 2.0; }") == 1.5, "real modulo");
    require(eval_number("fn main() { return -3.25; }") == -3.25, "real negation");
    require(eval_number("fn main() { return 1e3; }") == 1000.0,
            "exponent literal");
    require(eval_number("fn main() { return 2.5e-1; }") == 0.25,
            "negative exponent literal");

    require(eval_number("fn main() { return float(7); }") == 7.0, "float converts ints");
    require(eval_number("fn main() { return float(\"3.5\"); }") == 3.5,
            "float parses strings");
    require_eq(static_cast<std::int64_t>(eval_number("fn main() { return int(3.9); }")), 3,
               "int truncates reals");

    require(eval_number("fn main() { return sqrt(9.0); }") == 3.0, "sqrt builtin");
    require(eval_number("fn main() { return pow(2.0, 8.0); }") == 256.0,
            "pow builtin");
    require(eval_number("fn main() { return abs(-4.5); }") == 4.5, "abs builtin");
    require(eval_number("fn main() { return min(3.5, 1.5); }") == 1.5, "min builtin");
    require(eval_number("fn main() { return max(3.5, 1.5); }") == 3.5, "max builtin");
    require_eq(static_cast<std::int64_t>(eval_number("fn main() { return floor(2.9); }")), 2,
               "floor builtin");
    require_eq(static_cast<std::int64_t>(eval_number("fn main() { return ceil(2.1); }")), 3,
               "ceil builtin");
    require_eq(static_cast<std::int64_t>(eval_number("fn main() { return round(2.6); }")), 3,
               "round builtin");

    require(eval_number("fn main() { return 1 == 1.0; }") == 1.0,
            "cross type numeric equality");
    require(eval_number("fn main() { return 2.5 < 3; }") == 1.0,
            "cross type numeric ordering");

    require_eq(static_cast<std::int64_t>(eval_number(
        "fn main() {\n"
        "  if (0.0) { return 1; }\n"
        "  return 2;\n"
        "}")), 2, "zero real is false");
    require_eq(static_cast<std::int64_t>(eval_number(
        "fn main() {\n"
        "  if (0.5) { return 1; }\n"
        "  return 2;\n"
        "}")), 1, "nonzero real is true");

    require(eval_number(
        "fn main() {\n"
        "  var total = 0.0;\n"
        "  var i = 0;\n"
        "  while (i < 5) { total = total + 1.5; i = i + 1; }\n"
        "  return total;\n"
        "}") == 7.5, "real accumulator loop");

    require(eval_number(
        "fn main() {\n"
        "  var total = 0.0;\n"
        "  var i = 0;\n"
        "  while (i < 5) { total = total + 1.5; i = i + 1; }\n"
        "  return total;\n"
        "}", true) == 7.5, "real loop with the jit enabled");

    require_eq(static_cast<std::int64_t>(eval_number(
        "fn main() {\n"
        "  var m = map();\n"
        "  set(m, 1, 10);\n"
        "  return get(m, 1.0);\n"
        "}")), 10, "integral real and int share a map key");

    require_str(eval_output(
        "fn main() {\n"
        "  print(1.5);\n"
        "  print(2.0);\n"
        "  return 0;\n"
        "}"), "1.5\n2.0\n", "real printing");

    require(run_fails(
        "fn main() { return 1.0 / 0.0; }"), "real division by zero raises");

    require_eq(static_cast<std::int64_t>(eval_number(
        "fn main() {\n"
        "  var n = sqrt(-1.0);\n"
        "  if (n < 0.0) { return 1; }\n"
        "  if (n >= 0.0) { return 2; }\n"
        "  if (n == n) { return 4; }\n"
        "  return 3;\n"
        "}")), 3, "nan is unordered and unequal to itself");

    require_eq(static_cast<std::int64_t>(eval_number(
        "fn main() { if (9007199254740993 == 9007199254740992.0) { return 1; } return 2; }")),
        2, "wide int and real compare without rounding");

    require(run_fails(
        "fn main() { return sqrt(\"x\"); }"), "sqrt rejects non numbers");
}
