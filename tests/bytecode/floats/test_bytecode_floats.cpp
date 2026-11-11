#include "test_harness.h"

#include "bytecode/assembler.h"
#include "bytecode/disassembler.h"
#include "bytecode/verifier.h"
#include "common/error.h"
#include "gc/heap/heap.h"
#include "interpreter/vm.h"
#include "stdlib/numeric/numeric.h"

#include <string>

namespace {

double run_number(const std::string& src, bool jit = false) {
    virex::program p = virex::assemble(src, "floattest");
    virex::heap h(1 << 20);
    virex::vm_options o;
    o.jit = jit;
    o.hot_threshold = 2;
    o.gc_threshold = 4096;
    virex::vm m(p, h, o);
    virex::value v = m.run();
    if (virex::is_int(v)) {
        return static_cast<double>(virex::int_of(v));
    }
    return *virex::real_data(h.object_of(v));
}

bool divide_by_zero(const std::string& src) {
    try {
        (void)run_number(src);
    } catch (const virex::vm_error&) {
        return true;
    }
    return false;
}

}

void test_bytecode_floats() {
    using namespace virex;

    require(run_number(
        ".function main 0 0\n"
        "  push_real 1.5\n"
        "  push_real 2.5\n"
        "  add\n"
        "  ret\n") == 4.0, "real addition");

    require(run_number(
        ".function main 0 0\n"
        "  push_real 5.5\n"
        "  push 2\n"
        "  sub\n"
        "  ret\n") == 3.5, "real subtraction promotes");

    require(run_number(
        ".function main 0 0\n"
        "  push 3\n"
        "  push_real 2.0\n"
        "  mul\n"
        "  ret\n") == 6.0, "real multiplication promotes");

    require(run_number(
        ".function main 0 0\n"
        "  push 1\n"
        "  push_real 4.0\n"
        "  div\n"
        "  ret\n") == 0.25, "real division promotes");

    require(run_number(
        ".function main 0 0\n"
        "  push_real 7.5\n"
        "  push_real 2.0\n"
        "  mod\n"
        "  ret\n") == 1.5, "real modulo");

    require(run_number(
        ".function main 0 0\n"
        "  push_real 2.5\n"
        "  neg\n"
        "  ret\n") == -2.5, "real negation");

    require(run_number(
        ".function main 0 0\n"
        "  push 9\n"
        "  to_real\n"
        "  sqrt\n"
        "  ret\n") == 3.0, "to_real then sqrt");

    require(run_number(
        ".function main 0 0\n"
        "  push 2\n"
        "  push 10\n"
        "  pow\n"
        "  ret\n") == 1024.0, "pow");

    require(run_number(
        ".function main 0 0\n"
        "  push_real -4.5\n"
        "  abs\n"
        "  ret\n") == 4.5, "abs");

    require(run_number(
        ".function main 0 0\n"
        "  push_real 1.5\n"
        "  push_real 2.5\n"
        "  min\n"
        "  push_real 9.0\n"
        "  max\n"
        "  ret\n") == 9.0, "min and max");

    require(run_number(
        ".function main 0 0\n"
        "  push_real 2.9\n"
        "  floor\n"
        "  ret\n") == 2.0, "floor returns an int");

    require(run_number(
        ".function main 0 0\n"
        "  push_real 2.1\n"
        "  ceil\n"
        "  ret\n") == 3.0, "ceil returns an int");

    require(run_number(
        ".function main 0 0\n"
        "  push_real 2.6\n"
        "  round\n"
        "  ret\n") == 3.0, "round returns an int");

    require(run_number(
        ".function main 0 0\n"
        "  push 1\n"
        "  push_real 1.0\n"
        "  eq\n"
        "  ret\n") == 1.0, "cross type numeric equality");

    require(run_number(
        ".function main 0 0\n"
        "  push_real 0.0\n"
        "  jz yes\n"
        "  push 5\n"
        "  ret\n"
        "yes:\n"
        "  push 7\n"
        "  ret\n") == 7.0, "zero real is false in a branch");

    require(run_number(
        ".function main 0 0\n"
        "  push_real 0.25\n"
        "  jnz yes\n"
        "  push 5\n"
        "  ret\n"
        "yes:\n"
        "  push 7\n"
        "  ret\n") == 7.0, "nonzero real is true in a branch");

    // the jit compiles int only blocks. a block containing reals must fall
    // back to the interpreter and still produce the exact same result.
    const std::string loop =
        ".function main 0 2\n"
        "  push_real 0.0\n"
        "  store_local 0\n"
        "  push 0\n"
        "  store_local 1\n"
        "loop:\n"
        "  load_local 1\n"
        "  push 10\n"
        "  lt\n"
        "  jz done\n"
        "  load_local 0\n"
        "  push_real 1.5\n"
        "  add\n"
        "  store_local 0\n"
        "  load_local 1\n"
        "  push 1\n"
        "  add\n"
        "  store_local 1\n"
        "  jmp loop\n"
        "done:\n"
        "  load_local 0\n"
        "  ret\n";
    require(run_number(loop, false) == 15.0, "real loop interpreted");
    require(run_number(loop, true) == 15.0, "real loop with the jit enabled");

    require(divide_by_zero(
        ".function main 0 0\n"
        "  push_real 1.0\n"
        "  push_real 0.0\n"
        "  div\n"
        "  ret\n"), "real division by zero raises");

    program p = assemble(
        ".function main 0 0\n"
        "  push_real 1.5\n"
        "  ret\n", "floattest");
    verify(p, 65536);
    std::string text = disassemble(p);
    require(text.find("push_real 1.5") != std::string::npos,
            "disassembler prints real immediates");
}
// tbh same
// it compiles so whatever
