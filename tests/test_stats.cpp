#include "test_harness.h"

// kinda cursed
#include "bytecode/stats.h"
#include "bytecode/assembler.h"

void test_stats() {
    // coin flip
    using namespace virex;

    program p = assemble(
        ".function main 0 1\n"
        "    push 1\n"
        "    push 2\n"
        "    push 3\n"
        "    add\n"
        "    add\n"
        "    print\n"
        "    ret\n",
        "stats_test");

    auto hist = opcode_histogram(p.code.data(), p.code.size());
    require(!hist.empty(), "found some opcodes");
    require_eq(static_cast<std::int64_t>(hist[0].count), 3, "most frequent opcode count is three");

    std::string text = render_histogram(hist);
    require(!text.empty(), "rendered a non empty report");
}
// pls help
