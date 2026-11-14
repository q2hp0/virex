#include "test_harness.h"

#include "bytecode/assembler.h"
#include "common/error.h"
#include "common/value.h"
#include "gc/heap/heap.h"
#include "interpreter/vm.h"
#include "jit/jit.h"
#include "memory/exec_mem.h"

#include <cstdint>
#include <string>

namespace {

struct jit_case {
    std::int64_t result;
    std::uint64_t jit_blocks;
    std::size_t compiles;
    std::uint64_t interpreted;
};

// every case runs twice, once interpreted and once jitted, and the results have to match
jit_case run_case(const std::string& src, bool use_jit, std::uint64_t hot) {
    virex::program p = virex::assemble(src, "jitcase");
    virex::heap h(1 << 20);
    virex::vm_options o;
    o.jit = use_jit;
    o.hot_threshold = hot;
    o.gc_threshold = 4096;
    virex::vm m(p, h, o);
    virex::value v = m.run();
    jit_case out;
    out.result = virex::int_of(v);
    out.jit_blocks = m.stats().jit_blocks;
    out.compiles = m.jit()->compiled_count();
    out.interpreted = m.stats().interpreted_ops;
    return out;
}

bool run_fails(const std::string& src, bool use_jit) {
    virex::program p = virex::assemble(src, "jitfail");
    virex::heap h(1 << 20);
    virex::vm_options o;
    o.jit = use_jit;
    o.hot_threshold = 1;
    o.gc_threshold = 4096;
    virex::vm m(p, h, o);
    try {
        m.run();
    } catch (const virex::vm_error&) {
        return true;
    }
    return false;
}

}

void test_jit() {
    using namespace virex;

    std::string loop =
        ".function main 0 3\n"
        "  push 0\n"
        "  store_local 0\n"
        "  push 0\n"
        "  store_local 1\n"
        "loop:\n"
        "  load_local 1\n"
        "  push 2000\n"
        "  lt\n"
        "  jz done\n"
        "  load_local 0\n"
        "  load_local 1\n"
        "  load_local 1\n"
        "  mul\n"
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

    jit_case slow = run_case(loop, false, 4);
    jit_case fast = run_case(loop, true, 4);

    // Matching results are non-negotiable; the counters tell us whether the JIT actually earned its name.
    // same program, two engines, same result. if they disagree, somebody has explaining to do.
    // the counters below also make sure the jit actually showed up for work.
    require_eq(slow.result, fast.result, "jit matches interp");
    require_eq(slow.result, 2664667000LL, "sum of squares");
    require(fast.jit_blocks > 0, "jit ran blocks");
    require(fast.compiles >= 2, "jit compiled loop");
    require_eq(static_cast<std::int64_t>(slow.jit_blocks), 0, "no jit blocks when off");
    require_eq(static_cast<std::int64_t>(slow.compiles), 0, "no compiles when off");
    require(fast.interpreted < slow.interpreted, "jit reduced interpreted ops");

    jit_case cold = run_case(loop, true, 100000000);
    require_eq(cold.result, slow.result, "cold result");
    require_eq(static_cast<std::int64_t>(cold.jit_blocks), 0, "cold path stays interpreted");
    require_eq(static_cast<std::int64_t>(cold.compiles), 0, "cold path not compiled");

    std::string mixed =
        ".function main 0 4\n"
        "  push 0\n"
        "  store_local 0\n"
        "  push 0\n"
        "  store_local 1\n"
        "loop:\n"
        "  load_local 1\n"
        "  push 300\n"
        "  lt\n"
        "  jz done\n"
        "  load_local 0\n"
        "  load_local 1\n"
        "  push 7\n"
        "  eq\n"
        "  add\n"
        "  store_local 0\n"
        "  load_local 0\n"
        "  load_local 1\n"
        "  push 2\n"
        "  mul\n"
        "  neg\n"
        "  add\n"
        "  store_local 0\n"
        "  load_local 0\n"
        "  push 1\n"
        "  sub\n"
        "  store_local 0\n"
        "  load_local 1\n"
        "  push 1\n"
        "  add\n"
        "  store_local 1\n"
        "  jmp loop\n"
        "done:\n"
        "  load_local 0\n"
        "  ret\n";

    jit_case a = run_case(mixed, false, 3);
    jit_case b = run_case(mixed, true, 3);
    require_eq(a.result, b.result, "mixed ops match");
    require(b.jit_blocks > 0, "mixed jit blocks");
    require(b.compiles > 0, "mixed compiles");

    std::string non_int =
        ".function main 0 2\n"
        "  push_string \"x\"\n"
        "  store_local 0\n"
        "  push 0\n"
        "  store_local 1\n"
        "warm:\n"
        "  load_local 1\n"
        "  push 3\n"
        "  lt\n"
        "  jz bad\n"
        "  load_local 1\n"
        "  push 1\n"
        "  add\n"
        "  store_local 1\n"
        "  jmp warm\n"
        "bad:\n"
        "  load_local 0\n"
        "  push 0\n"
        "  lt\n"
        "  jz end\n"
        "  push 1\n"
        "  ret\n"
        "end:\n"
        "  push 2\n"
        "  ret\n";

    require(run_fails(non_int, false), "interp rejects non int compare");
    require(run_fails(non_int, true), "jit bails on non int compare");

    // div/mod with negative operands, the jit and interpreter must agree on
    // truncation direction and on the remainder sign
    std::string division =
        ".function main 0 3\n"
        "  push 0\n"
        "  store_local 0\n"
        "  push 0\n"
        "  store_local 1\n"
        "  push 600\n"
        "  store_local 2\n"
        "loop:\n"
        "  load_local 1\n"
        "  load_local 2\n"
        "  lt\n"
        "  jz done\n"
        "  load_local 1\n"
        "  push 200\n"
        "  sub\n"
        "  push 7\n"
        "  div\n"
        "  load_local 0\n"
        "  add\n"
        "  store_local 0\n"
        "  load_local 1\n"
        "  push 200\n"
        "  sub\n"
        "  push 11\n"
        "  mod\n"
        "  load_local 0\n"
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

    jit_case di = run_case(division, false, 3);
    jit_case dj = run_case(division, true, 3);
    require_eq(di.result, dj.result, "div/mod differential");
    require(dj.jit_blocks > 0, "div/mod block used jit");
    require(dj.compiles > 0, "div/mod block compiled");

    // bitwise and shifts, including a shift count that is only known at run
    // time so the cl based encodings actually get exercised
    std::string bits =
        ".function main 0 4\n"
        "  push 0\n"
        "  store_local 0\n"
        "  push 0\n"
        "  store_local 1\n"
        "  push 500\n"
        "  store_local 2\n"
        "loop:\n"
        "  load_local 1\n"
        "  load_local 2\n"
        "  lt\n"
        "  jz done\n"
        "  load_local 0\n"
        "  load_local 1\n"
        "  push 12345\n"
        "  bxor\n"
        "  load_local 1\n"
        "  push 3\n"
        "  band\n"
        "  shl\n"
        "  push 7\n"
        "  band\n"
        "  add\n"
        "  store_local 0\n"
        "  load_local 0\n"
        "  load_local 1\n"
        "  push 6\n"
        "  shr\n"
        "  push 777\n"
        "  bor\n"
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

    jit_case bi = run_case(bits, false, 3);
    jit_case bj = run_case(bits, true, 3);
    require_eq(bi.result, bj.result, "bitwise/shift differential");
    require(bj.jit_blocks > 0, "bitwise block used jit");
    require(bj.compiles > 0, "bitwise block compiled");

    // globals live outside the operand stack, the jit reaches them through
    // the state pointer and both engines must see the same slot
    std::string globals =
        ".globals 1\n"
        ".function main 0 3\n"
        "  push 0\n"
        "  store_global 0\n"
        "  push 0\n"
        "  store_local 0\n"
        "  push 500\n"
        "  store_local 1\n"
        "loop:\n"
        "  load_local 0\n"
        "  load_local 1\n"
        "  lt\n"
        "  jz done\n"
        "  load_global 0\n"
        "  load_local 0\n"
        "  push 3\n"
        "  mul\n"
        "  push 1\n"
        "  add\n"
        "  add\n"
        "  store_global 0\n"
        "  load_local 0\n"
        "  push 1\n"
        "  add\n"
        "  store_local 0\n"
        "  jmp loop\n"
        "done:\n"
        "  load_global 0\n"
        "  ret\n";

    jit_case gi = run_case(globals, false, 3);
    jit_case gj = run_case(globals, true, 3);
    require_eq(gi.result, gj.result, "global differential");
    require(gj.jit_blocks > 0, "global block used jit");
    require(gj.compiles > 0, "global block compiled");

    // a direct call ends native code, and the interpreter has to receive the
    // function index, the argument count and the return pc intact
    std::string direct =
        ".function main 0 4\n"
        "  push 100\n"
        "  store_local 0\n"
        "  push 0\n"
        "  store_local 1\n"
        "  push 300\n"
        "  store_local 2\n"
        "loop:\n"
        "  load_local 1\n"
        "  load_local 2\n"
        "  lt\n"
        "  jz done\n"
        "  load_local 0\n"
        "  load_local 1\n"
        "  push 7\n"
        "  call add3 3\n"
        "  store_local 0\n"
        "  load_local 1\n"
        "  push 1\n"
        "  add\n"
        "  store_local 1\n"
        "  jmp loop\n"
        "done:\n"
        "  load_local 0\n"
        "  ret\n"
        ".function add3 3 0\n"
        "  load_local 0\n"
        "  load_local 1\n"
        "  add\n"
        "  load_local 2\n"
        "  add\n"
        "  ret\n";

    jit_case ci = run_case(direct, false, 1);
    jit_case cj = run_case(direct, true, 1);
    require_eq(ci.result, cj.result, "direct call differential");
    require_eq(cj.result, 47050, "direct call result");
    require(cj.jit_blocks > 0, "direct call block used jit");
    require(cj.compiles >= 2, "direct call compiled caller and callee");

    // recursion forces a call block and a return block to enter native code
    // repeatedly while frames are created and destroyed by the interpreter
    std::string recurse =
        ".function main 0 3\n"
        "  push 0\n"
        "  store_local 0\n"
        "  push 0\n"
        "  store_local 1\n"
        "  push 120\n"
        "  store_local 2\n"
        "loop:\n"
        "  load_local 1\n"
        "  load_local 2\n"
        "  lt\n"
        "  jz done\n"
        "  load_local 1\n"
        "  call sum_to 1\n"
        "  load_local 0\n"
        "  add\n"
        "  store_local 0\n"
        "  load_local 1\n"
        "  push 1\n"
        "  add\n"
        "  store_local 1\n"
        "  jmp loop\n"
        "done:\n"
        "  load_local 0\n"
        "  ret\n"
        ".function sum_to 1 1\n"
        "  load_local 0\n"
        "  push 1\n"
        "  lt\n"
        "  jz step\n"
        "  push 0\n"
        "  ret\n"
        "step:\n"
        "  load_local 0\n"
        "  load_local 0\n"
        "  push 1\n"
        "  sub\n"
        "  call sum_to 1\n"
        "  add\n"
        "  ret\n";

    jit_case ri = run_case(recurse, false, 1);
    jit_case rj = run_case(recurse, true, 1);
    require_eq(ri.result, rj.result, "recursive call differential");
    require_eq(rj.result, 287980, "recursive call result");
    require(rj.jit_blocks > 0, "recursive call block used jit");
    require(rj.compiles >= 3, "recursive call compiled call and ret blocks");

    // a block whose first instruction is a guarded add has nowhere to fall
    // back to inside itself. the vm has to interpret that instruction once
    // instead of re-entering the same native code forever
    std::string first_bail =
        ".function main 0 4\n"
        "  push 0\n"
        "  store_local 0\n"
        "  push 0\n"
        "  store_local 1\n"
        "  push 60\n"
        "  store_local 2\n"
        "loop:\n"
        "  load_local 0\n"
        "  load_local 2\n"
        "  lt\n"
        "  jz done\n"
        "  load_local 1\n"
        "  push 5\n"
        "  call half 1\n"
        "  add\n"
        "  store_local 1\n"
        "  load_local 0\n"
        "  push 1\n"
        "  add\n"
        "  store_local 0\n"
        "  jmp loop\n"
        "done:\n"
        "  load_local 1\n"
        "  to_int\n"
        "  ret\n"
        ".function half 1 0\n"
        "  load_local 0\n"
        "  push_real 0.5\n"
        "  mul\n"
        "  ret\n";

    jit_case fi = run_case(first_bail, false, 1);
    jit_case fj = run_case(first_bail, true, 1);
    require_eq(fi.result, fj.result, "first instruction bail differential");
    require_eq(fj.result, 150, "first instruction bail result");
    require(fj.jit_blocks > 0, "first instruction bail still used jit");
    require(fj.compiles >= 2, "first instruction bail compiled blocks");

    // an unsupported instruction in the middle of a block should not throw
    // away the arithmetic before it. the native prefix runs, then the
    // interpreter takes over at the gc instruction
    std::string partial =
        ".function main 0 3\n"
        "  push 0\n"
        "  store_local 0\n"
        "  push 0\n"
        "  store_local 1\n"
        "  push 200\n"
        "  store_local 2\n"
        "loop:\n"
        "  load_local 0\n"
        "  load_local 2\n"
        "  lt\n"
        "  jz done\n"
        "  load_local 1\n"
        "  load_local 0\n"
        "  add\n"
        "  store_local 1\n"
        "  gc\n"
        "  load_local 0\n"
        "  push 1\n"
        "  add\n"
        "  store_local 0\n"
        "  jmp loop\n"
        "done:\n"
        "  load_local 1\n"
        "  ret\n";

    jit_case pi = run_case(partial, false, 1);
    jit_case pj = run_case(partial, true, 1);
    require_eq(pi.result, pj.result, "partial block differential");
    require_eq(pj.result, 19900, "partial block result");
    require(pj.jit_blocks > 0, "partial block used jit");
    require(pj.compiles >= 2, "partial block compiled native prefix");

    // -2^62 / -1 would fault the cpu, so both engines reject it
    std::string overflow =
        ".function main 0 3\n"
        "  push 0\n"
        "  store_local 0\n"
        "  push 0\n"
        "  store_local 1\n"
        "  push 40\n"
        "  store_local 2\n"
        "loop:\n"
        "  load_local 1\n"
        "  load_local 2\n"
        "  lt\n"
        "  jz done\n"
        "  push -4611686018427387904\n"
        "  push -1\n"
        "  div\n"
        "  load_local 0\n"
        "  add\n"
        "  store_local 0\n"
        "  push -4611686018427387904\n"
        "  push -1\n"
        "  mod\n"
        "  load_local 0\n"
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

    // -2^62 / -1 would fault the cpu (idiv overflow). the interpreter raises
    // an overflow error and the jit bails so both engines agree
    require(run_fails(overflow, false), "interp rejects integer overflow");
    require(run_fails(overflow, true), "jit bails on integer overflow");

    // divide by zero has to raise the same error from both engines
    std::string divzero =
        ".function main 0 2\n"
        "  push 0\n"
        "  store_local 0\n"
        "  push 0\n"
        "  store_local 1\n"
        "loop:\n"
        "  load_local 1\n"
        "  push 100\n"
        "  lt\n"
        "  jz done\n"
        "  push 5\n"
        "  push 0\n"
        "  div\n"
        "  pop\n"
        "  load_local 1\n"
        "  push 1\n"
        "  add\n"
        "  store_local 1\n"
        "  jmp loop\n"
        "done:\n"
        "  push 1\n"
        "  ret\n";
    require(run_fails(divzero, false), "interp catches div by zero");
    require(run_fails(divzero, true), "jit bails and interp catches div by zero");

    exec_mem raw(64);
    const std::uint8_t code[] = {0xB8, 42, 0x00, 0x00, 0x00, 0xC3};
    for (std::size_t i = 0; i < sizeof(code); ++i) {
        raw.data()[i] = code[i];
    }
    raw.seal();
    require(raw.executable(), "exec page sealed");
    using tiny_fn = int (*)();
    require_eq(raw.entry<tiny_fn>()(), 42, "raw machine code");
}
