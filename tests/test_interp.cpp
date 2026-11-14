#include "test_harness.h"

#include "bytecode/assembler.h"
#include "common/error.h"
#include "debugger/trace_walker.h"
#include "gc/heap/heap.h"
#include "interpreter/vm.h"

#include <string>

namespace {

struct fuel_run {
    bool exhausted = false;
    std::uint64_t ops = 0;
    std::uint64_t jit_blocks = 0;
    std::int64_t value = 0;
};

fuel_run run_fuel(const std::string& src, std::uint64_t fuel) {
    virex::program p = virex::assemble(src, "fuel");
    virex::heap h(1 << 20);
    virex::vm_options o;
    o.fuel = fuel;
    o.jit = true;
    o.hot_threshold = 1;
    o.gc_threshold = 1024;
    virex::vm m(p, h, o);

    fuel_run r;
    try {
        r.value = virex::int_of(m.run());
    } catch (const virex::vm_error&) {
        r.exhausted = true;
    }
    r.ops = m.stats().interpreted_ops;
    r.jit_blocks = m.stats().jit_blocks;
    return r;
}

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

    // a runtime error is only useful if it can name the file and line of every
    // frame, including the caller that got us here
    program traced_program = assemble(
        ".name \"trace\"\n"
        ".function main 0 0\n"
        ".file \"main.vx\"\n"
        ".line 10\n"
        "  call boom 0\n"
        "  ret\n"
        ".function boom 0 0\n"
        ".file \"lib/util.vx\"\n"
        ".line 4\n"
        "  push 1\n"
        "  push 0\n"
        "  div\n"
        "  ret\n",
        "trace");
    heap traced_heap(1 << 20);
    vm_options traced_options;
    traced_options.jit = false;
    vm traced_vm(traced_program, traced_heap, traced_options);
    bool saw_trace = false;
    try {
        traced_vm.run();
    } catch (const vm_error& e) {
        trace_walker walker(traced_vm);
        std::vector<stack_frame> frames = walker.walk(e.pc);
        require_eq(static_cast<std::int64_t>(frames.size()), 2,
                   "trace has both frames");
        require_str(frames[0].file, "lib/util.vx", "innermost file");
        require_eq(frames[0].line, 4, "innermost line");
        require_str(frames[0].name, "boom", "innermost function");
        require_str(frames[1].file, "main.vx", "caller file");
        require_eq(frames[1].line, 10, "caller line");
        require_str(frames[1].name, "main", "caller function");
        std::string text = walker.render(frames);
        require(text.find("lib/util.vx:4 (boom)") != std::string::npos,
                "trace names the failing source");
        require(text.find("main.vx:10 (main)") != std::string::npos,
                "trace names the caller");
        saw_trace = true;
    }
    require(saw_trace, "division by zero reached the trace");

    // one instruction costs one unit, and the program gets to spend it
    fuel_run exact = run_fuel(".function main 0 0\n  push 7\n  ret\n", 2);
    require(!exact.exhausted, "budget equal to the program fits");
    require_eq(exact.value, 7, "budgeted result");
    require_eq(static_cast<std::int64_t>(exact.ops), 2, "two ops were charged");

    fuel_run short_budget = run_fuel(".function main 0 0\n  push 7\n  ret\n", 1);
    require(short_budget.exhausted, "one unit less runs out");
    require_eq(static_cast<std::int64_t>(short_budget.ops), 1,
               "an exhausted run stops charging at the limit");

    fuel_run forever = run_fuel(
        ".function main 0 0\nloop:\n  jmp loop\n", 100);
    require(forever.exhausted, "a loop with no exit runs out of budget");
    require_eq(static_cast<std::int64_t>(forever.ops), 100,
               "the loop spent exactly the budget");

    // native blocks execute instructions the budget cannot see, so a bounded
    // run stays interpreted even when the loop is hot enough for the jit
    fuel_run hot = run_fuel(
        ".function main 0 1\n"
        "  push 0\n"
        "  store_local 0\n"
        "loop:\n"
        "  load_local 0\n"
        "  push 1\n"
        "  add\n"
        "  store_local 0\n"
        "  load_local 0\n"
        "  push 10\n"
        "  lt\n"
        "  jnz loop\n"
        "  load_local 0\n"
        "  ret\n", 1000);
    require(!hot.exhausted, "a loop that ends fits in the budget");
    require_eq(hot.value, 10, "budgeted loop result");
    require_eq(static_cast<std::int64_t>(hot.jit_blocks), 0,
               "fuel keeps execution out of native blocks");
}
