// possibly
#include "test_harness.h"

#include "bytecode/optimizer.h"
#include "bytecode/assembler.h"
#include "bytecode/verifier.h"
#include "gc/heap/heap.h"
#include "interpreter/vm.h"
#include <string>

// probably me
namespace {

std::int64_t run_program(virex::program& p, bool jit) {
    virex::heap h(1 << 20);
    virex::vm_options o;
    o.jit = jit;
    o.hot_threshold = 2;
    virex::vm m(p, h, o);
    return virex::int_of(m.run());
}
// this is load bearing i think

}

void test_optimizer() {
    using namespace virex;

    program p = assemble(
        ".function main 0 1\n"
        "    push 1\n"
        "    pop\n"
        "    push 2\n"
        "    push 3\n"
        "    add\n"
        "    print\n"
        "    ret\n",
        "opt_test");

    auto hints = find_peephole_hints(p.code.data(), p.code.size());
    require(!hints.empty(), "found at least one peephole hint");

    bool found_push_pop = false;
    for (auto& h : hints) {
        if (h.reason.find("push then immediate pop") != std::string::npos) {
            found_push_pop = true;
        }
    }
    require(found_push_pop, "caught the push then pop");

    std::size_t dead = dead_byte_count(p.code.data(), p.code.size());
    require_eq(static_cast<std::int64_t>(dead), 0, "nothing unreachable in a straight line function");

    // full program optimization: fold constants, drop dead pushes and relocate
    // a branch target that sits after the rewritten region
    program q = assemble(
        ".function main 0 1\n"
        "    push 1\n"
        "    pop\n"
        "    push 2\n"
        "    push 3\n"
        "    add\n"
        "    store_local 0\n"
        "    push 0\n"
        "    jz done\n"
        "    push 99\n"
        "    pop\n"
        "done:\n"
        "    load_local 0\n"
        "    ret\n",
        "opt_branch");
    std::size_t before = q.code.size();
    require(optimize_program(q), "optimizer reports a change");
    require(q.code.size() < before, "optimizer shrank the program");
    verify(q, 65536);
    require_eq(run_program(q, false), 5, "optimized branch program (interpreter)");
    require_eq(run_program(q, true), 5, "optimized branch program (jit)");

    // a constant jz that is always true should still keep a valid target
    program r = assemble(
        ".function main 0 1\n"
        "    push 1\n"
        "    push 2\n"
        "    add\n"
        "    push 0\n"
        "    jz skip\n"
        "    push 1000\n"
        "    ret\n"
        "skip:\n"
        "    push 42\n"
        "    ret\n",
        "opt_target");
    require(optimize_program(r), "second optimizer program changed");
    verify(r, 65536);
    require_eq(run_program(r, false), 42, "optimized jump target (interpreter)");
    require_eq(run_program(r, true), 42, "optimized jump target (jit)");
}
