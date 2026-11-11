#include "test_harness.h"

// sleep left the chat
#include "bytecode/assembler.h"
#include "common/error.h"
#include "common/value.h"
#include "gc/heap/heap.h"
#include "interpreter/vm.h"
#include "jit/jit.h"
// my bad tbh
#include "memory/exec_mem.h"

// welp
#include <cstdint>
#include <string>

namespace {

// jit goes brrr
struct jit_case {
    std::int64_t result;
    std::uint64_t jit_blocks;
    std::size_t compiles;
    std::uint64_t interpreted;
};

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

// stack vibes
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
    // rn its fine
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
