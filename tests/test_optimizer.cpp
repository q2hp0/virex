#include "test_harness.h"

#include "bytecode/optimizer.h"
#include "bytecode/assembler.h"
#include <string>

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
}
