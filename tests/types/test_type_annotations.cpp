#include "test_harness.h"

#include "common/error.h"
#include "gc/heap/heap.h"
#include "interpreter/vm.h"
#include "lang/lang.h"
#include "lang/module.h"

#include <sstream>
#include <string>

namespace {

using namespace virex;

std::string run_source(const std::string& src) {
    program p = compile_language(src, "typetest");
    heap h(1 << 20);
    std::ostringstream out;
    vm_options o;
    o.jit = false;
    o.gc_threshold = 4096;
    o.out = &out;
    vm m(p, h, o);
    m.run();
    return out.str();
}

vm_error run_error(const std::string& src) {
    try {
        (void)run_source(src);
    } catch (const vm_error& e) {
        return e;
    }
    throw std::runtime_error("expected the script to fail");
}

bool compile_fails(const std::string& src) {
    try {
        (void)compile_language(src, "typetest");
    } catch (const lang_error&) {
        return true;
    }
    return false;
}

}

void test_type_annotations() {
    using namespace virex;

    require_str(run_source(
        "fn add(a: int, b: int): int { return a + b; }\n"
        "fn main() { println(add(4, 5)); }\n"), "9\n", "typed parameters");

    // a real annotation accepts an int, and mixing one real operand with an
    // int promotes the arithmetic. the value itself is not rewritten.
    require_str(run_source(
        "fn scale(n: real, by: real): real { return n * by; }\n"
        "fn main() { println(scale(2, 3.5)); }\n"), "7.0\n",
        "real annotation accepts an int argument");

    require_str(run_source(
        "fn maybe(name: string?): string {\n"
        "  if (name == null) { return \"none\"; }\n"
        "  return name;\n"
        "}\n"
        "fn main() { println(maybe(null)); println(maybe(\"x\")); }\n"),
        "none\nx\n", "optional parameter accepts null");

    require_str(run_source(
        "fn main() {\n"
        "  let n: int = 2;\n"
        "  n = n * 3;\n"
        "  println(n);\n"
        "}\n"), "6\n", "typed local stays typed on reassignment");

    require_str(run_source(
        "var total: int = 1;\n"
        "fn main() {\n"
        "  total = total + 4;\n"
        "  println(total);\n"
        "}\n"), "5\n", "typed global stays typed on reassignment");

    require_str(run_source(
        "fn main() {\n"
        "  let f = fn(a: int): int { return a * 2; };\n"
        "  println(f(21));\n"
        "}\n"), "42\n", "lambda parameters and return are annotated");

    vm_error param = run_error(
        "fn add(a: int): int { return a + 1; }\n"
        "fn main() { println(add(\"no\")); }\n");
    require_str(param.kind, "type", "parameter mismatch kind");
    require_str(param.name, "check_type", "parameter mismatch origin");

    vm_error ret = run_error(
        "fn f(): int { return \"no\"; }\n"
        "fn main() { println(f()); }\n");
    require_str(ret.kind, "type", "return mismatch kind");
    require_str(ret.name, "check_type", "return mismatch origin");

    vm_error local = run_error(
        "fn main() { let n: int = \"no\"; println(n); }\n");
    require_str(local.kind, "type", "local mismatch kind");

    vm_error assign = run_error(
        "fn main() { let n: int = 1; n = \"no\"; println(n); }\n");
    require_str(assign.kind, "type", "reassignment mismatch kind");
    require(assign.what() && std::string(assign.what()).find("expected int") !=
                                std::string::npos,
            "reassignment names the expected type");

    vm_error global = run_error(
        "var total: int = 1;\n"
        "fn main() { total = \"no\"; println(total); }\n");
    require_str(global.kind, "type", "global reassignment mismatch kind");

    vm_error implicit = run_error(
        "fn f(): int { println(\"no return\"); }\n"
        "fn main() { println(f()); }\n");
    require_str(implicit.kind, "type", "falling off a typed function fails");

    require(compile_fails("fn f(a: Bogus): int { return 1; }\n"
                          "fn main() { println(f(1)); }\n"),
            "unknown annotation is a compile error");

    require(compile_fails("fn f(): Bogus { return 1; }\n"
                          "fn main() { println(f()); }\n"),
            "unknown return annotation is a compile error");

    // the editor path must tolerate a type it has not resolved yet
    module_compile_context context;
    context.source_name = "editor.vx";
    context.lenient_types = true;
    context.require_main = false;
    module_unit unit = compile_module(
        "fn f(a: Bogus): Bogus { return a; }\n", context);
    require_eq(static_cast<std::int64_t>(unit.functions.size()), 1,
               "lenient analysis compiles the fragment");
}
