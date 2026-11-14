#include "test_harness.h"

#include "bytecode/assembler.h"
#include "common/value.h"
#include "gc/heap/heap.h"
#include "interpreter/vm.h"
#include "jit/jit.h"

#include <cstdint>
#include <random>
#include <sstream>
#include <string>

namespace {

using namespace virex;

std::int64_t run(const program& p, bool use_jit, std::uint64_t hot) {
    program copy = p;
    heap h(1 << 20);
    vm_options o;
    o.jit = use_jit;
    o.hot_threshold = hot;
    o.gc_threshold = 4096;
    vm m(copy, h, o);
    value result = m.run();
    if (use_jit) {
        require(m.jit()->compiled_count() > 0, "fuzz program compiled");
    }
    require(h.validate(), "fuzz heap valid");
    return int_of(result);
}

// every generated program is arithmetic wrapped in one loop, so a failure narrows down to an opcode
std::string make_program(std::mt19937& rng) {
    static const char* ops[] = {
        "add", "sub", "mul", "band", "bor", "bxor", "shl", "shr",
    };
    std::ostringstream s;
    s << ".globals 1\n";
    s << ".function main 0 3\n";
    s << "  push 0\n  store_local 0\n";
    s << "  push 0\n  store_local 1\n";
    s << "  push 200\n  store_local 2\n";
    s << "  push 0\n  store_global 0\n";
    s << "loop:\n";
    s << "  load_local 1\n  load_local 2\n  lt\n  jz done\n";

    std::uniform_int_distribution<int> op_pick(0, 7);
    std::uniform_int_distribution<int> const_pick(-20, 20);
    std::uniform_int_distribution<int> div_pick(1, 13);
    std::uniform_int_distribution<int> shift_pick(1, 15);
    std::uniform_int_distribution<int> shape(0, 3);

    for (int k = 0; k < 12; ++k) {
        const char* op = ops[op_pick(rng)];
        s << "  load_local 0\n";
        int pick = shape(rng);
        if (pick == 0) {
            s << "  load_local 1\n";
        } else if (pick == 1) {
            s << "  push " << const_pick(rng) << "\n";
        } else {
            s << "  load_local 1\n  push " << div_pick(rng) << "\n  add\n";
        }
        s << "  " << op << "\n";
        s << "  store_local 0\n";
    }

    // a div and a mod with a guaranteed nonzero constant denominator
    s << "  load_local 0\n  push " << div_pick(rng) << "\n  div\n";
    s << "  load_local 1\n  push " << div_pick(rng) << "\n  add\n";
    s << "  mod\n  store_local 0\n";

    s << "  load_local 0\n  push " << shift_pick(rng) << "\n  shl\n";
    s << "  load_local 0\n  push " << shift_pick(rng) << "\n  shr\n";
    s << "  add\n  store_local 0\n";

    // thread a value through a global so load/store_global stays covered
    s << "  load_global 0\n  load_local 0\n  add\n  store_global 0\n";
    s << "  load_global 0\n  load_local 1\n  push 3\n  mul\n  add\n  store_global 0\n";

    s << "  load_local 1\n  push 1\n  add\n  store_local 1\n";
    s << "  jmp loop\n";
    s << "done:\n";
    s << "  load_local 0\n  load_global 0\n  add\n  ret\n";
    return s.str();
}

}

void test_fuzz() {
    std::mt19937 rng(0x5eed1234u);
    // same seed, same program, two execution engines; a mismatch is a real bug
    for (int i = 0; i < 40; ++i) {
        program p = assemble(make_program(rng), "fuzz");
        std::int64_t slow = run(p, false, 2);
        std::int64_t fast = run(p, true, 2);
        require_eq(slow, fast, "fuzz differential seed " + std::to_string(i));
    }
}
