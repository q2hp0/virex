#include "test_harness.h"

#include "gc/heap/heap.h"
#include "interpreter/vm.h"
#include "lang/lang.h"
#include "module/encoder.h"
#include "module/vxc_format.h"
#include "stdlib/native/native.h"

#include <sstream>
#include <string>
#include <vector>

namespace {

std::int64_t eval_int(const std::string& src, bool gc_stress = false) {
    virex::program p = virex::compile_language(src, "functiontest");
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
    virex::program p = virex::compile_language(src, "functiontest");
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
        (void)virex::compile_language(src, "functiontest");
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

void test_lang_functions() {
    using namespace virex;

    // a returned closure keeps the captured value after its frame is gone
    require_eq(eval_int(
        "fn make_adder(n) {\n"
        "  return fn (x) { return x + n; };\n"
        "}\n"
        "fn main() {\n"
        "  let a = make_adder(5);\n"
        "  let b = make_adder(9);\n"
        "  return a(10) * 100 + b(10);\n"
        "}"), 1519, "returned closures capture independent values");

    // higher order calls through parameters
    require_eq(eval_int(
        "fn twice(f, x) { return f(f(x)); }\n"
        "fn main() {\n"
        "  return twice(fn (v) { return v * 3; }, 2);\n"
        "}"), 18, "closures pass as higher order arguments");

    require_eq(eval_int(
        "fn apply(f, v) { return f(v); }\n"
        "fn inc(x) { return x + 1; }\n"
        "fn main() { return apply(inc, 41); }\n"
        ), 42, "named functions become callable values");

    require_eq(eval_int(
        "fn fib(n) {\n"
        "  if (n < 2) { return n; }\n"
        "  return fib(n - 1) + fib(n - 2);\n"
        "}\n"
        "fn main() {\n"
        "  let f = fib;\n"
        "  return f(10);\n"
        "}"), 55, "function values recurse through their name");

    // the local name is bound before the literal body compiles, so a lambda
    // can call itself through the shared cell
    require_eq(eval_int(
        "fn main() {\n"
        "  let fact = fn (n) {\n"
        "    if (n <= 1) { return 1; }\n"
        "    return n * fact(n - 1);\n"
        "  };\n"
        "  return fact(5);\n"
        "}"), 120, "local function literals can recurse");

    require_eq(eval_int(
        "fn make(base) {\n"
        "  let walk = fn (n) { if (n <= 0) { return base; } return walk(n - 1) + 1; };\n"
        "  return walk(3);\n"
        "}\n"
        "fn main() { return make(10) * 100 + make(20); }"),
        1323, "recursive literals capture outer cells too");

    // each call creates a fresh cell, so two counters never share state
    require_eq(eval_int(
        "fn counter(start) {\n"
        "  let n = start;\n"
        "  return fn () { n = n + 1; return n; };\n"
        "}\n"
        "fn main() {\n"
        "  let a = counter(0);\n"
        "  let b = counter(10);\n"
        "  a();\n"
        "  a();\n"
        "  return a() * 100 + b();\n"
        "}"), 311, "each counter call creates an independent cell");

    // a shared cell stays alive after its frame when closures still hold it
    require_eq(eval_int(
        "fn pair() {\n"
        "  let n = 0;\n"
        "  return [fn () { n = n + 1; return n; }, fn () { return n; }];\n"
        "}\n"
        "fn main() {\n"
        "  let p = pair();\n"
        "  p[0]();\n"
        "  p[0]();\n"
        "  return p[1]();\n"
        "}", true), 2, "shared cells survive dead frames under gc stress");

    // writes through a closure update the outer local because both share a cell
    require_eq(eval_int(
        "fn main() {\n"
        "  let n = 1;\n"
        "  let bump = fn () { n = n + 10; return n; };\n"
        "  let inside = bump();\n"
        "  return n * 1000 + inside;\n"
        "}"), 11011, "captured locals are shared by reference");

    // two closures over the same local observe each other's writes
    require_eq(eval_int(
        "fn main() {\n"
        "  let n = 0;\n"
        "  let inc = fn () { n = n + 1; return n; };\n"
        "  let read = fn () { return n; };\n"
        "  inc();\n"
        "  inc();\n"
        "  return read() * 100 + n;\n"
        "}"), 202, "closures over one local share its cell");

    // a captured parameter is a cell owned by its function call
    require_eq(eval_int(
        "fn make(n) {\n"
        "  let bump = fn () { n = n + 1; return n; };\n"
        "  let read = fn () { return n; };\n"
        "  bump();\n"
        "  return read() * 100 + n;\n"
        "}\n"
        "fn main() {\n"
        "  let a = make(5);\n"
        "  let b = make(20);\n"
        "  return a * 1000 + b;\n"
        "}"), 608121, "captured parameters follow call instances");

    // two levels of nesting share the same cell through the middle frame
    require_eq(eval_int(
        "fn outer() {\n"
        "  let n = 0;\n"
        "  let mid = fn () {\n"
        "    return fn () { n = n + 1; return n; };\n"
        "  };\n"
        "  let bump = mid();\n"
        "  bump();\n"
        "  bump();\n"
        "  return n;\n"
        "}\n"
        "fn main() { return outer(); }"), 2, "shared cells cross several frames");

    // a later write to the outer local is visible to an existing closure
    require_eq(eval_int(
        "fn main() {\n"
        "  let n = 1;\n"
        "  let read = fn () { return n; };\n"
        "  n = 5;\n"
        "  return read();\n"
        "}"), 5, "closures see later writes to captured locals");

    // for-in binds a fresh cell each iteration, so loop closures keep values
    require_eq(eval_int(
        "fn main() {\n"
        "  let fs = [];\n"
        "  for (x in [1, 2, 3]) { push(fs, fn () { return x; }); }\n"
        "  return fs[0]() * 100 + fs[1]() * 10 + fs[2]();\n"
        "}"), 123, "for-in closures capture per iteration cells");

    // a local declared inside a loop is a new cell each pass
    require_eq(eval_int(
        "fn main() {\n"
        "  let fs = [];\n"
        "  let i = 0;\n"
        "  while (i < 3) {\n"
        "    let v = i;\n"
        "    push(fs, fn () { return v; });\n"
        "    i += 1;\n"
        "  }\n"
        "  return fs[0]() * 100 + fs[1]() * 10 + fs[2]();\n"
        "}"), 12, "loop body locals get fresh cells");

    // a catch variable can be captured after the handler returns
    require_eq(eval_int(
        "fn main() {\n"
        "  let f;\n"
        "  try { throw 7; } catch (e) { f = fn () { return e; }; }\n"
        "  return f();\n"
        "}"), 7, "catch variables can be captured");

    // two levels of nesting shares values across frames
    require_eq(eval_int(
        "fn outer(a) {\n"
        "  let b = 10;\n"
        "  return fn (c) {\n"
        "    return fn (d) { return a + b + c + d; };\n"
        "  };\n"
        "}\n"
        "fn main() {\n"
        "  let mid = outer(1);\n"
        "  let deep = mid(100);\n"
        "  return deep(1000) + deep(2000);\n"
        "}"), 3222, "captures cross several frames");

    // captured objects keep their identity inside a shared cell
    require_eq(eval_int(
        "fn main() {\n"
        "  let xs = [];\n"
        "  let add = fn (v) { push(xs, v); return len(xs); };\n"
        "  add(4);\n"
        "  add(5);\n"
        "  return len(xs) * 10 + xs[1];\n"
        "}"), 25, "captured heap objects keep their identity");

    // a method can hand out a closure over self; the record stays shared
    require_eq(eval_int(
        "type Counter { n }\n"
        "fn Counter.bumpfn(self) {\n"
        "  return fn () { self.n = self.n + 1; return self.n; };\n"
        "}\n"
        "fn main() {\n"
        "  let c = Counter(0);\n"
        "  let b = c.bumpfn();\n"
        "  b();\n"
        "  b();\n"
        "  return c.n;\n"
        "}"), 2, "closures capture self and keep the record shared");

    // function values in lists and maps are called through indexed reads
    require_eq(eval_int(
        "fn main() {\n"
        "  let fs = [fn (x) { return x + 1; }, fn (x) { return x * 2; }];\n"
        "  fs[1] = fn (x) { return x * x; };\n"
        "  let table = map();\n"
        "  set(table, \"a\", fn (x) { return x + 2; });\n"
        "  return fs[0](10) + fs[1](9) + get(table, \"a\")(10);\n"
        "}"), 104, "indexed function values are callable");

    // function valued fields are called when no method of that name exists
    require_eq(eval_int(
        "type Box { f }\n"
        "fn main() {\n"
        "  let b = Box(fn (v) { return v * 2; });\n"
        "  return b.f(21);\n"
        "}"), 42, "call a function held in a record field");

    // a real method still wins over the field path
    require_eq(eval_int(
        "type Box { v }\n"
        "fn Box.get(self) { return self.v; }\n"
        "fn main() {\n"
        "  let b = Box(7);\n"
        "  return b.get();\n"
        "}"), 7, "member calls keep method dispatch");

    require_str(eval_output(
        "fn main() {\n"
        "  let f = fn (x) { return x; };\n"
        "  print(f);\n"
        "}"), "<fn lambda>\n", "anonymous functions format as lambda");

    require_str(eval_output(
        "fn named(x) { return x; }\n"
        "fn main() { print(named); }\n"
        ), "<fn named>\n", "named function values format by name");

    // builtins and registered natives become tiny forwarding thunks
    require_eq(eval_int(
        "fn apply(f, v) { return f(v); }\n"
        "fn main() {\n"
        "  let n = len;\n"
        "  let a = abs;\n"
        "  return n([1, 2, 3]) * 10 + apply(a, -4);\n"
        "}"), 34, "builtins are first class values");

    require_str(eval_output(
        "fn main() {\n"
        "  let p = print;\n"
        "  p(7);\n"
        "  print(p);\n"
        "}"), "7\n<fn print>\n", "builtin values format by name");

    require_eq(eval_int(
        "fn main() {\n"
        "  let s = split;\n"
        "  let parts = s(\"a,b,c\", \",\");\n"
        "  return len(parts);\n"
        "}"), 3, "native functions are first class values");

    require(run_fails(
        "fn main() {\n"
        "  let n = len;\n"
        "  return n();\n"
        "}\n"), "builtin thunks keep their arity");

    require_eq(eval_int(
        "fn make() { return fn () { throw \"boom\"; }; }\n"
        "fn main() {\n"
        "  try {\n"
        "    let f = make();\n"
        "    f();\n"
        "  } catch (e) {\n"
        "    return len(e);\n"
        "  }\n"
        "  return 0;\n"
        "}"), 4, "throwing across an indirect call unwinds cleanly");

    // closures and their captured objects must survive a full collection
    require_eq(eval_int(
        "fn build(n) {\n"
        "  let marks = [];\n"
        "  let step = fn (i) { push(marks, i); return len(marks); };\n"
        "  let i = 0;\n"
        "  while (i < n) { step(i); i += 1; }\n"
        "  return len(marks);\n"
        "}\n"
        "fn main() {\n"
        "  let total = 0;\n"
        "  let i = 0;\n"
        "  while (i < 200) {\n"
        "    total += build(5);\n"
        "    i += 1;\n"
        "  }\n"
        "  return total;\n"
        "}", true), 1000, "closures and captures survive gc stress");

    require(compile_fails(
        "fn main() { return missing; }\n"),
        "a bare unknown name is not a function value");

    require_eq(eval_int(
        "fn main() { return (fn (a) { return a + 1; })(41); }\n"),
        42, "a parenthesized function literal can be called");

    require(run_fails(
        "fn main() {\n"
        "  let x = 3;\n"
        "  return x(1);\n"
        "}\n"), "calling a non function value fails");

    require(run_fails(
        "fn main() {\n"
        "  let f = fn (a, b) { return a + b; };\n"
        "  return f(1);\n"
        "}\n"), "wrong closure arity fails at run time");

    require(run_fails(
        "type Box { v }\n"
        "fn main() {\n"
        "  let b = Box(1);\n"
        "  return b.v();\n"
        "}\n"), "calling a non callable field fails");

    // the container keeps the hidden closure code and the calls together
    {
        const std::string src =
            "fn make(n) { return fn (x) { return x + n; }; }\n"
            "fn main() {\n"
            "  let f = make(40);\n"
            "  return f(2);\n"
            "}";
        program p = compile_language(src, "functiontest");
        vxc_module mod = program_to_vxc(p);
        std::vector<std::uint8_t> bytes = encode_vxc(mod);
        vxc_module back;
        require(decode_vxc(bytes.data(), bytes.size(), back),
                "function module decodes");
        program restored = vxc_to_program(back);
        heap h(1 << 20);
        vm_options o;
        o.jit = false;
        vm m(restored, h, o);
        require_eq(int_of(m.run()), 42, "closures survive a vxc roundtrip");
    }

    require_eq(eval_int(
        "fn main() {\n"
        "  fn fact(n) {\n"
        "    if (n <= 1) { return 1; }\n"
        "    return n * fact(n - 1);\n"
        "  }\n"
        "  return fact(5);\n"
        "}"), 120, "named local functions can recurse");

    require_eq(eval_int(
        "fn make(by) {\n"
        "  fn add(x) { return x + by; }\n"
        "  return add;\n"
        "}\n"
        "fn main() { return make(10)(32); }"),
        42, "named local functions capture outer parameters");

    require_eq(eval_int(
        "fn main() {\n"
        "  let n = 1;\n"
        "  fn bump() { n += 1; return n; }\n"
        "  bump();\n"
        "  return n * 10 + bump();\n"
        "}"), 23, "named local functions share outer cells");

    require_eq(eval_int(
        "fn main() {\n"
        "  let fs = [];\n"
        "  for (i, v in [1, 2, 3]) {\n"
        "    fn f() { return i * 10 + v; }\n"
        "    push(fs, f);\n"
        "  }\n"
        "  return fs[0]() + fs[1]() * 10 + fs[2]() * 100;\n"
        "}"), 2421, "local functions get a fresh cell each loop pass");

    require_eq(eval_int(
        "fn make(by) {\n"
        "  fn add(x) { return x + by; }\n"
        "  return add;\n"
        "}\n"
        "fn main() { return make(2)(40); }", true),
        42, "local function closures survive gc stress");

    require_eq(eval_int(
        "fn main() {\n"
        "  fn early(n) { return later(n) + 1; }\n"
        "  fn later(n) { return n * 2; }\n"
        "  return early(5);\n"
        "}\n"),
        11, "a local function may refer to one declared later");

    require_eq(eval_int(
        "fn main() {\n"
        "  fn even(n) { if (n == 0) { return true; } return odd(n - 1); }\n"
        "  fn odd(n) { if (n == 0) { return false; } return even(n - 1); }\n"
        "  return even(10) * 10 + odd(7);\n"
        "}\n"), 11, "local functions can call each other");

    require_eq(eval_int(
        "fn main() {\n"
        "  let n = 3;\n"
        "  fn add(x) { n += x; return n; }\n"
        "  fn twice(x) { return add(x) + add(x); }\n"
        "  return twice(2);\n"
        "}\n"), 12, "mutually recursive local functions share cells");

    require_eq(eval_int(
        "fn main() {\n"
        "  let fs = [];\n"
        "  for (i in range(3)) {\n"
        "    fn pair(n) { return n * 2; }\n"
        "    push(fs, fn () { return pair(i); });\n"
        "  }\n"
        "  return fs[0]() + fs[1]() * 10 + fs[2]() * 100;\n"
        "}\n", true), 420, "hoisted local functions survive gc stress");

    require(compile_fails(
                "fn main() { fn dup() { return 1; } fn dup() { return 2; } }"),
            "a local function name is declared once per block");
    require(compile_fails(
                "fn main() { { fn inner() { return 1; } } return inner(); }"),
            "a local function is scoped to its block");

    // extern fn: compile-time declaration, runtime native binding
    {
        virex::register_native_entries({
            {"__test_extern_add", 2, [](virex::native_context&, const virex::value* args, std::size_t) -> virex::value {
                return virex::make_int(virex::int_of(args[0]) + virex::int_of(args[1]));
            }, 2, 2},
        });
        require_eq(eval_int(
            "extern fn __test_extern_add(a: int, b: int): int;\n"
            "fn main() { return __test_extern_add(20, 22); }\n"),
            42, "extern fn calls registered native");
        require_eq(eval_int(
            "extern fn __test_extern_add(a: int, b: int): int;\n"
            "fn main() { let f = __test_extern_add; return f(1, 2); }\n"),
            3, "extern fn can be used as value");
        require(compile_fails(
            "extern fn __test_extern_add(a: int, b: int): int;\n"
            "fn main() { return __test_extern_add(1); }\n"),
            "extern fn arity checked at compile time");
        require(run_fails(
            "extern fn __test_extern_missing(x: int): int;\n"
            "fn main() { return __test_extern_missing(1); }\n"),
            "unbound extern fn gives runtime error");
    }
}
