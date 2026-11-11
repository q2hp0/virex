#include "test_harness.h"

#include "bytecode/assembler.h"
#include "common/error.h"
#include "gc/heap/heap.h"
#include "interpreter/vm.h"

#include <string>

namespace {

// not my best work ngl
std::int64_t run_int(const std::string& src, bool jit = false, std::size_t heap_bytes = 1 << 20) {
    virex::program p = virex::assemble(src, "test");
    virex::heap h(heap_bytes);
    virex::vm_options o;
    o.jit = jit;
    o.hot_threshold = 4;
    o.gc_threshold = 1024;
    virex::vm m(p, h, o);
    virex::value v = m.run();
    return virex::int_of(v);
}

}

void test_interp() {
    using namespace virex;

    require_eq(run_int(
        ".function main 0 0\n"
        "  push 10\n"
        "  push 3\n"
        "  sub\n"
        "  push 4\n"
        "  mul\n"
        "  push 2\n"
        "  div\n"
        "  ret\n"), 14, "arith");

    require_eq(run_int(
        ".function main 0 2\n"
        "  push 0\n"
        "  store_local 0\n"
        "  push 1\n"
        "  store_local 1\n"
        "loop:\n"
        "  load_local 1\n"
        "  push 100\n"
        "  gt\n"
        "  jnz done\n"
        "  load_local 0\n"
        "  load_local 1\n"
        "  add\n"
        "  store_local 0\n"
        "  load_local 1\n"
        "  push 1\n"
        "  add\n"
        "  store_local 1\n"
        "  jmp loop\n"
        "done:\n"
        "  load_local 0\n"
        "  ret\n"), 5050, "loop sum");

    require_eq(run_int(
        ".function main 0 1\n"
        "  push 15\n"
        "  call fib 1\n"
        "  ret\n"
        ".function fib 1 1\n"
        "  load_local 0\n"
        "  push 2\n"
        "  lt\n"
        "  jz rec\n"
        "  load_local 0\n"
        "  ret\n"
        "rec:\n"
        "  load_local 0\n"
        "  push 1\n"
        "  sub\n"
        "  call fib 1\n"
        "  load_local 0\n"
        "  push 2\n"
        "  sub\n"
        "  call fib 1\n"
        "  add\n"
        "  ret\n"), 610, "fib");

    require_eq(run_int(
        ".globals 1\n"
        ".function main 0 0\n"
        "  push 77\n"
        "  store_global 0\n"
        "  load_global 0\n"
        "  ret\n"), 77, "global");

    require_eq(run_int(
        ".function main 0 0\n"
        "  push_string \"hello\"\n"
        "  len\n"
        "  ret\n"), 5, "string len");

    require_eq(run_int(
        ".function main 0 0\n"
        "  push 5\n"
        "  push 6\n"
        "  new_list 2\n"
        "  len\n"
        "  ret\n"), 2, "list len");

    bool div_zero = false;
    try {
        run_int(".function main 0 0\n  push 1\n  push 0\n  div\n  ret\n");
    } catch (const vm_error&) {
        div_zero = true;
    }
    require(div_zero, "division by zero");
}
// i owe u an explanation
// past me was wild
