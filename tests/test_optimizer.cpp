#include "test_harness.h"

#include "bytecode/optimizer.h"
#include "bytecode/assembler.h"
#include "bytecode/verifier.h"
#include "gc/heap/heap.h"
#include "interpreter/vm.h"
#include <exception>
#include <string>

namespace {

std::int64_t run_program(virex::program& p, bool jit) {
    virex::heap h(1 << 20);
    virex::vm_options o;
    o.jit = jit;
    o.hot_threshold = 2;
    virex::vm m(p, h, o);
    return virex::int_of(m.run());
}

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

    // the optimizer only reports hints today; this checks the report, not a rewrite
    auto hints = find_peephole_hints(p.code.data(), p.code.size());
    require(!hints.empty(), "found at least one peephole hint");

    bool found_push_pop = false;
    for (auto& h : hints) {
        if (h.reason.find("push then immediate pop") != std::string::npos) {
            found_push_pop = true;
        }
    }
    require(found_push_pop, "caught the push then pop");

    // a straight line has no unreachable bytes, so zero is the boring correct answer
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
    // the target sits after the rewritten region, so every branch offset crossing it has to move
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

    // folding has to stop at the same 63-bit boundary the tagged value uses,
    // otherwise the optimized program answers a question the interpreter never saw
    program s = assemble(
        ".function main 0 2\n"
        "    push 4611686018427387903\n"
        "    push 1\n"
        "    add\n"
        "    push 0\n"
        "    gt\n"
        "    ret\n",
        "opt_wrap_add");
    std::int64_t plain = run_program(s, false);
    require_eq(plain, 0, "max int plus one wraps below zero");
    program so = s;
    require(optimize_program(so), "overflow fold program changed");
    verify(so, 65536);
    require_eq(run_program(so, false), plain, "optimizer wraps add like the interpreter");
    require_eq(run_program(so, true), plain, "optimized wrap add stays stable");

    program sh = assemble(
        ".function main 0 2\n"
        "    push 4096\n"
        "    push 10\n"
        "    push 59\n"
        "    shl\n"
        "    gt\n"
        "    ret\n",
        "opt_wrap_shift");
    std::int64_t shift_plain = run_program(sh, false);
    require_eq(shift_plain, 1, "the shifted value wraps negative");
    program sho = sh;
    require(optimize_program(sho), "overflow shift program changed");
    verify(sho, 65536);
    require_eq(run_program(sho, false), shift_plain,
               "optimizer wraps shift like the interpreter");

    // negating the minimum int is an error, and folding must not turn it into a value
    program mn = assemble(
        ".function main 0 1\n"
        "    push -4611686018427387904\n"
        "    neg\n"
        "    ret\n",
        "opt_neg_min");
    bool threw = false;
    try {
        run_program(mn, false);
    } catch (const std::exception&) {
        threw = true;
    }
    require(threw, "negating the minimum int fails before optimization");
    optimize_program(mn);
    threw = false;
    try {
        run_program(mn, false);
    } catch (const std::exception&) {
        threw = true;
    }
    require(threw, "optimizer does not fold away the minimum neg overflow");
}
