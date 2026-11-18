#include "test_harness.h"

#include "bytecode/assembler.h"
#include "bytecode/disassembler.h"
#include "bytecode/verifier.h"
#include "common/error.h"
#include "common/value.h"
#include "gc/heap/heap.h"
#include "interpreter/vm.h"
#include "lang/lang.h"

#include <cstdint>
#include <sstream>
#include <string>

namespace {

std::int64_t eval(const std::string& src, bool use_jit = false) {
    virex::program p = virex::compile_language(src, "langtest");
    virex::heap h(1 << 20);
    virex::vm_options o;
    o.jit = use_jit;
    o.hot_threshold = 2;
    o.gc_threshold = 4096;
    virex::vm m(p, h, o);
    return virex::int_of(m.run());
}

// compile, emit the plain assembly, assemble it again, and run that instead
std::int64_t eval_round_trip(const std::string& src) {
    virex::program p = virex::compile_language(src, "langtest");
    virex::verify(p, 1 << 16);
    virex::program q = virex::assemble(
        virex::disassemble(p, virex::disasm_style::assembly), "langtest-dump");
    virex::verify(q, 1 << 16);
    virex::heap h(1 << 20);
    virex::vm_options o;
    o.jit = false;
    o.gc_threshold = 4096;
    virex::vm m(q, h, o);
    return virex::int_of(m.run());
}

std::string eval_output(const std::string& src) {
    virex::program p = virex::compile_language(src, "langtest");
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
        virex::program p = virex::compile_language(src, "bad");
        (void)p;
    } catch (const virex::lang_error&) {
        return true;
    }
    return false;
}

}

void test_lang() {
    require_eq(eval("fn main() { return 2 + 3 * 4; }"), 14, "precedence");
    require_eq(eval("fn main() { return (2 + 3) * 4; }"), 20, "grouping");
    require_eq(eval("fn main() { return -5 + 2; }"), -3, "unary minus");
    require_eq(eval("fn main() { return (5 & 3) | (1 << 4); }"), 17, "bitwise");
    require_eq(eval("fn main() { return 40 >> 2; }"), 10, "shift right");
    require_eq(eval("fn main() { return 17 % 5; }"), 2, "modulo");
    require_eq(eval("fn main() { return 17 / 5; }"), 3, "division");

    require_eq(eval(
                   "fn fib(n) {\n"
                   "  if (n < 2) { return n; }\n"
                   "  return fib(n - 1) + fib(n - 2);\n"
                   "}\n"
                   "fn main() { return fib(10); }\n"),
               55, "recursive fib");
    require_eq(eval_round_trip(
                   "fn fib(n) {\n"
                   "  if (n < 2) { return n; }\n"
                   "  return fib(n - 1) + fib(n - 2);\n"
                   "}\n"
                   "fn main() { return fib(10); }\n"),
               55, "recursive fib through emitted assembly");
    require_eq(eval_round_trip(
                   "type Point { x, y }\n"
                   "fn Point.sum(self) { return self.x + self.y; }\n"
                   "fn main() {\n"
                   "  let p = Point(6, 9);\n"
                   "  return p.sum();\n"
                   "}\n"),
               15, "records through emitted assembly");
    require_eq(eval_round_trip(
                   "fn make_adder(by) {\n"
                   "  return fn (x) { return x + by; };\n"
                   "}\n"
                   "fn main() { return make_adder(2)(40); }\n"),
               42, "closures through emitted assembly");

    require_eq(eval(
                   "var total = 100;\n"
                   "fn add(x) { total += x; return total; }\n"
                   "fn main() { add(5); add(7); return total; }\n"),
               112, "global mutation");
    require_eq(eval(
                   "var a = 2;\n"
                   "var b = a * 3;\n"
                   "fn main() { return a + b; }\n"),
               8, "global init order");

    require_eq(eval(
                   "fn main() {\n"
                   "  let sum = 0;\n"
                   "  let i = 0;\n"
                   "  while (i < 20) {\n"
                   "    i += 1;\n"
                   "    if (i == 9) { continue; }\n"
                   "    if (i > 17) { break; }\n"
                   "    if (i % 2 == 0) { continue; }\n"
                   "    sum += i;\n"
                   "  }\n"
                   "  return sum;\n"
                   "}\n"),
               72, "loop control flow");

    require_eq(eval(
                   "fn classify(n) {\n"
                   "  if (n < 0) { return 0 - 1; }\n"
                   "  else if (n == 0) { return 0; }\n"
                   "  return 1;\n"
                   "}\n"
                   "fn main() { return classify(-4) + classify(0) + classify(9); }\n"),
               0, "else if chain");

    require_eq(eval(
                   "fn main() {\n"
                   "  let x = 10;\n"
                   "  x *= 3;\n"
                   "  x /= 2;\n"
                   "  x %= 7;\n"
                   "  x |= 8;\n"
                   "  x &= 12;\n"
                   "  x ^= 1;\n"
                   "  x <<= 2;\n"
                   "  x >>= 1;\n"
                   "  return x;\n"
                   "}\n"),
               18, "compound assignment");
    require_eq(eval(
                   "var g = 1;\n"
                   "fn main() { g <<= 3; g %= 5; return g; }\n"),
               3, "global compound assignment");

    require_eq(eval(
                   "fn main() {\n"
                   "  let xs = [10, 20, 30];\n"
                   "  push(xs, 40);\n"
                   "  let a = xs[1];\n"
                   "  return a + len(xs);\n"
                   "}\n"),
               24, "list literal and index");
    require_eq(eval(
                   "fn main() {\n"
                   "  let xs = [1, 2, 3];\n"
                   "  push(xs, 4);\n"
                   "  let last = pop(xs);\n"
                   "  return last * 10 + len(xs);\n"
                   "}\n"),
               43, "list pop");
    require_eq(eval(
                   "fn main() {\n"
                   "  let xs = [1, 3];\n"
                   "  insert(xs, 1, 2);\n"
                   "  let mid = xs[1];\n"
                   "  let gone = remove(xs, 0);\n"
                   "  return mid * 10 + gone + len(xs);\n"
                   "}\n"),
               23, "list insert and remove");
    require_eq(eval(
                   "fn main() {\n"
                   "  let xs = [1, 2, 3];\n"
                   "  xs[1] = 9;\n"
                   "  return xs[0] + xs[1] + xs[2];\n"
                   "}\n"),
               13, "indexed assignment");
    require_eq(eval(
                   "fn main() {\n"
                   "  let xs = [10, 20, 30];\n"
                   "  xs[0] += 5;\n"
                   "  xs[1] -= 2;\n"
                   "  xs[2] *= 3;\n"
                   "  xs[0] <<= 1;\n"
                   "  return xs[0] + xs[1] + xs[2];\n"
                   "}\n"),
               138, "compound indexed assignment");
    require_eq(eval(
                   "var xs = [1, 2];\n"
                   "fn main() { xs[1] = 40; return xs[0] + xs[1]; }\n"),
               41, "global indexed assignment");
    require_eq(eval(
                   "fn main() {\n"
                   "  let xs = [1, 2, 3, 4];\n"
                   "  xs[1] = xs[2] + xs[3];\n"
                   "  return xs[1];\n"
                   "}\n"),
               7, "indexed assignment evaluates once");
    require_eq(eval(
                   "type Point { x, y }\n"
                   "fn main() {\n"
                   "  let grid = [[Point(1, 2), Point(3, 4)]];\n"
                   "  grid[0][1].x = 30;\n"
                   "  grid[0][0].y += 5;\n"
                   "  return grid[0][1].x + grid[0][0].y;\n"
                   "}\n"),
               37, "chained place assignment");
    require_eq(eval(
                   "type Inner { v }\n"
                   "type Outer { inner, list }\n"
                   "fn main() {\n"
                   "  let o = Outer(Inner(1), [10, 20]);\n"
                   "  o.inner.v = 5;\n"
                   "  o.list[1] += 3;\n"
                   "  return o.inner.v * 100 + o.list[1];\n"
                   "}\n"),
               523, "field and index chain in one place");
    require_eq(eval(
                   "var calls = 0;\n"
                   "fn idx() { calls += 1; return 1; }\n"
                   "fn main() {\n"
                   "  let xs = [0, 0, 0];\n"
                   "  xs[idx()] = 9;\n"
                   "  return xs[1] * 10 + calls;\n"
                   "}\n"),
               91, "chained place evaluates its index once");

    require_eq(eval(
                   "fn main() {\n"
                   "  let sum = 0;\n"
                   "  for (let i = 0; i < 10; i += 1) { sum += i; }\n"
                   "  return sum;\n"
                   "}\n"),
               45, "for loop");
    require_eq(eval(
                   "fn main() {\n"
                   "  let sum = 0;\n"
                   "  for (let i = 0; i < 20; i += 1) {\n"
                   "    if (i % 2 == 0) { continue; }\n"
                   "    if (i > 13) { break; }\n"
                   "    sum += i;\n"
                   "  }\n"
                   "  return sum;\n"
                   "}\n"),
               49, "for loop break and continue");
    require_eq(eval(
                   "fn main() {\n"
                   "  let i = 0;\n"
                   "  for (; ; i += 1) {\n"
                   "    if (i == 12) { break; }\n"
                   "  }\n"
                   "  return i;\n"
                   "}\n"),
               12, "for loop without condition");
    require_eq(eval(
                   "fn main() {\n"
                   "  let xs = [0, 0, 0, 0];\n"
                   "  for (let i = 0; i < 4; i += 1) { xs[i] = i * i; }\n"
                   "  return xs[2] + xs[3];\n"
                   "}\n"),
               13, "for loop indexed store");
    require_eq(eval(
                   "fn main() {\n"
                   "  let outer = 100;\n"
                   "  for (let i = 0; i < 3; i += 1) { let inner = i; }\n"
                   "  for (let i = 10; i < 13; i += 1) { outer += 1; }\n"
                   "  return outer;\n"
                   "}\n"),
               103, "for scopes allow reuse");
    require_eq(eval(
                   "fn main() {\n"
                   "  let i = 100;\n"
                   "  { let i = 5; }\n"
                   "  return i;\n"
                   "}\n"),
               100, "block shadow restores outer");

    require_eq(eval(
                   "fn main() {\n"
                   "  let s = \"ab\" + \"cd\";\n"
                   "  return len(s) + find(s, \"cd\");\n"
                   "}\n"),
               6, "string concat and find");
    require_eq(eval("fn main() { return len(slice(\"abcdef\", 1, 4)); }"),
               3, "string slice");
    require_eq(eval("fn main() { return len(str(1234)); }"), 4, "to string");
    require_eq(eval("fn main() { return int(\"42\") + 1; }"), 43, "to int");
    require_eq(eval("fn main() { return int(null); }"), 0, "int of null");

    require_eq(eval("fn main() { return 1 == 1; }"), 1, "equality true");
    require_eq(eval("fn main() { return 1 != 1; }"), 0, "equality false");
    require_eq(eval("fn main() { return 3 < 4; }"), 1, "less than");
    require_eq(eval("fn main() { return !0; }"), 1, "logical not");
    require_eq(eval("fn main() { return null == null; }"), 1, "null equality");
    require_eq(eval("fn main() { return (1 && 2) + (0 || 3); }"), 2,
               "logical operators");
    require_eq(eval("fn main() { return 0 && (1 / 0); }"), 0,
               "and short circuits");
    require_eq(eval("fn main() { return 1 || (1 / 0); }"), 1,
               "or short circuits");

    require_eq(eval(
                   "fn main() {\n"
                   "  let x = 5;\n"
                   "  { let y = 6; x = x + y; }\n"
                   "  return x;\n"
                   "}\n"),
               11, "nested block");

    // the same source must behave the same when the jit takes over
    std::string hot =
        "fn main() {\n"
        "  let sum = 0;\n"
        "  let i = 0;\n"
        "  while (i < 900) {\n"
        "    sum += (i * 7 + 3) / 5;\n"
        "    sum += (i * 11 + 1) % 13;\n"
        "    i += 1;\n"
        "  }\n"
        "  return sum;\n"
        "}\n";
    require_eq(eval(hot, false), eval(hot, true), "language jit differential");

    require_str(eval_output(
                    "fn main() {\n"
                    "  print(7);\n"
                    "  print(\"hi\");\n"
                    "  println([1, 2]);\n"
                    "  return 0;\n"
                    "}\n"),
                "7\nhi\n[1, 2]\n", "print output");

    require(!compile_fails("fn main() { return 1; }\n"), "valid program compiles");
    require(compile_fails("fn helper() { return 1; }"), "missing main rejected");
    require(compile_fails("fn main() { return missing; }"), "unknown name rejected");
    require(compile_fails("fn main() { return 1 + ; }"), "bad expression rejected");
    require(compile_fails("fn main() { return \"oops; }"), "unterminated string rejected");
    require(compile_fails("fn main() { break; }"), "break outside loop rejected");
    require(compile_fails("fn main() { return 1 }"), "missing semicolon rejected");

    // conditional expressions pick one branch and nest to the right
    require_eq(eval("fn main() { return 1 ? 10 : 20; }"), 10, "ternary true");
    require_eq(eval("fn main() { return 0 ? 10 : 20; }"), 20, "ternary false");
    require_eq(eval("fn main() { return 0 ? 1 : 1 ? 2 : 3; }"), 2,
               "nested ternary");
    require_eq(eval("fn main() { var a = 4; return a > 3 ? a * 2 : a; }"), 8,
               "ternary with expression branches");

    // do while runs at least once and honours break and continue
    require_eq(eval(
                   "fn main() {\n"
                   "  var i = 0;\n"
                   "  var s = 0;\n"
                   "  do { i += 1; s += i; } while (i < 3);\n"
                   "  return s;\n"
                   "}\n"),
               6, "do while accumulates");
    require_eq(eval(
                   "fn main() {\n"
                   "  var i = 10;\n"
                   "  do { i += 1; } while (i < 5);\n"
                   "  return i;\n"
                   "}\n"),
               11, "do while always runs once");
    require_eq(eval(
                   "fn main() {\n"
                   "  var i = 0;\n"
                   "  var s = 0;\n"
                   "  do {\n"
                   "    i += 1;\n"
                   "    if (i == 2) { continue; }\n"
                   "    if (i == 4) { break; }\n"
                   "    s += i;\n"
                   "  } while (i < 10);\n"
                   "  return s;\n"
                   "}\n"),
               1 + 3, "do while continue and break");

    // bitwise complement and else if chains
    require_eq(eval("fn main() { return ~5; }"), -6, "bitwise complement");
    require_eq(eval(
                   "fn main() {\n"
                   "  var n = 2;\n"
                   "  if (n == 1) { return 10; }\n"
                   "  else if (n == 2) { return 20; }\n"
                   "  else { return 30; }\n"
                   "}\n"),
               20, "else if chain");
}
