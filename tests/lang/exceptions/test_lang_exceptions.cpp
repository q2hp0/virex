#include "test_harness.h"

#include "common/error.h"
#include "gc/heap/heap.h"
#include "interpreter/vm.h"
#include "lang/lang.h"

#include <cstdint>
#include <sstream>
#include <string>

namespace {

std::int64_t eval(const std::string& src, bool use_jit = false) {
    virex::program p = virex::compile_language(src, "exctest");
    virex::heap h(1 << 20);
    virex::vm_options o;
    o.jit = use_jit;
    o.hot_threshold = 2;
    o.gc_threshold = 4096;
    virex::vm m(p, h, o);
    return virex::int_of(m.run());
}

std::string eval_output(const std::string& src) {
    virex::program p = virex::compile_language(src, "exctest");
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

bool uncaught_raises(const std::string& src) {
    try {
        virex::program p = virex::compile_language(src, "bad");
        virex::heap h(1 << 20);
        virex::vm_options o;
        o.jit = false;
        virex::vm m(p, h, o);
        m.run();
    } catch (const virex::vm_error&) {
        return true;
    }
    return false;
}

}

void test_lang_exceptions() {
    using namespace virex;

    require_eq(eval(
        "fn main() {\n"
        "  let seen = 0;\n"
        "  try { throw 5; } catch (e) { seen = e; }\n"
        "  return seen;\n"
        "}"), 5, "catch binds the thrown value");

    require_eq(eval(
        "fn main() {\n"
        "  let x = 0;\n"
        "  try { x = 1; } catch (e) { x = 2; }\n"
        "  return x;\n"
        "}"), 1, "try without a throw runs normally");

    require_eq(eval(
        "fn main() {\n"
        "  let seen = 0;\n"
        "  try { throw 9; } catch { seen = 3; }\n"
        "  return seen;\n"
        "}"), 3, "bare catch works");

    require_eq(eval(
        "fn boom(n) { throw n; }\n"
        "fn main() {\n"
        "  try { boom(11); } catch (e) { return e; }\n"
        "  return 0;\n"
        "}"), 11, "throw crosses a call frame");

    require_eq(eval(
        "fn main() {\n"
        "  let total = 0;\n"
        "  try {\n"
        "    try { throw 1; } catch (e) { throw e + 10; }\n"
        "  } catch (e2) {\n"
        "    total = e2;\n"
        "  }\n"
        "  return total;\n"
        "}"), 11, "nested try rethrows outward");

    require_eq(eval(
        "fn f() {\n"
        "  try { return 5; } catch (e) { return 9; }\n"
        "}\n"
        "fn main() { return f(); }"), 5, "return from a try body");

    require_eq(eval(
        "fn main() {\n"
        "  let total = 0;\n"
        "  for (let i = 0; i < 5; i += 1) {\n"
        "    try { if (i % 2 == 0) { throw i; } } catch (e) { continue; }\n"
        "    total += 10;\n"
        "  }\n"
        "  return total;\n"
        "}"), 20, "continue from a catch");

    require_eq(eval(
        "fn main() {\n"
        "  let total = 0;\n"
        "  let i = 0;\n"
        "  while (i < 10) {\n"
        "    try {\n"
        "      if (i == 3) { break; }\n"
        "      total += i;\n"
        "    } catch (e) { total = -1; }\n"
        "    i += 1;\n"
        "  }\n"
        "  return total;\n"
        "}"), 3, "break from a try body");

    // thrown heap values are ordinary values and stay alive until caught
    require_eq(eval(
        "fn main() {\n"
        "  let got = 0;\n"
        "  try { throw [1, 2, 3]; } catch (e) { got = len(e); }\n"
        "  return got;\n"
        "}"), 3, "throw a list");

    require_eq(eval(
        "fn main() {\n"
        "  let got = 0;\n"
        "  let m = map();\n"
        "  set(m, \"a\", 4);\n"
        "  try { throw m; } catch (e) { got = get(e, \"a\"); }\n"
        "  return got;\n"
        "}"), 4, "throw a map");

    require_eq(eval(
        "fn main() {\n"
        "  let total = 0;\n"
        "  let i = 0;\n"
        "  while (i < 300) {\n"
        "    try { if (i % 7 == 0) { throw i; } total += 100; }\n"
        "    catch (e) { total += 1; }\n"
        "    i += 1;\n"
        "  }\n"
        "  return total;\n"
        "}", true), 25743, "exceptions under the jit");

    require_str(eval_output(
        "fn main() {\n"
        "  try { throw \"bad thing\"; }\n"
        "  catch (e) { print(e); }\n"
        "}"), "bad thing\n", "caught throw is printable");

    require(compile_fails("fn main() { try { } }"),
            "try requires a catch");
    require(compile_fails("fn main() { throw; }"),
            "throw requires a value");
    require(compile_fails(
        "fn main() { try { throw 1; } catch (e) { } return e; }"),
        "catch variable is scoped to the catch block");
    require(compile_fails("fn main() { break; }"),
            "break still needs a loop");
    require(uncaught_raises("fn main() { throw 1; }"),
            "uncaught language throw becomes a vm error");

    require_str(eval_output(
        "fn mark(s) { println(s); }\n"
        "fn f() {\n"
        "  defer mark(\"second\");\n"
        "  defer mark(\"first\");\n"
        "  println(\"body\");\n"
        "  return 7;\n"
        "}\n"
        "fn main() { println(f()); }\n"),
        "body\nfirst\nsecond\n7\n", "defers run in reverse order on return");

    require_str(eval_output(
        "fn main() {\n"
        "  if (false) { defer println(\"skipped\"); }\n"
        "  println(\"body\");\n"
        "}\n"),
        "body\n", "a defer that was never reached does not run");

    require_str(eval_output(
        "fn main() {\n"
        "  let x = 1;\n"
        "  defer println(x);\n"
        "  x = 2;\n"
        "}\n"),
        "1\n", "deferred arguments are captured at the defer statement");

    require_str(eval_output(
        "fn inner() { defer println(\"inner\"); throw \"boom\"; }\n"
        "fn outer() { defer println(\"outer\"); inner(); }\n"
        "fn main() {\n"
        "  try { outer(); } catch (e) { println(e); }\n"
        "}\n"),
        "inner\nouter\nboom\n", "defers run while an exception unwinds frames");

    require_str(eval_output(
        "fn f() {\n"
        "  defer println(\"clean\");\n"
        "  let xs = [1];\n"
        "  println(xs[5]);\n"
        "}\n"
        "fn main() {\n"
        "  try { f(); } catch (e) { println(\"caught\"); }\n"
        "}\n"),
        "clean\ncaught\n", "defers run for runtime errors that become catchable");

    require_str(eval_output(
        "type R { name }\n"
        "fn R.close(self) { println(self.name); }\n"
        "fn main() {\n"
        "  let r = R(\"closed\");\n"
        "  defer r.close();\n"
        "  println(\"body\");\n"
        "}\n"),
        "body\nclosed\n", "defer supports method calls");

    require_eq(eval(
        "fn mark() { }\n"
        "fn f() { defer mark(); return 42; }\n"
        "fn main() { return f(); }", true), 42, "defers still work under the jit");

    require(compile_fails("fn main() { defer 1; }"),
            "defer requires a call");
    require(compile_fails(
        "fn main() { for (i in range(2)) { defer println(i); } }"),
        "defer in a loop is rejected");
}
