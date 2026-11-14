#include "test_harness.h"
#include "bytecode/cfg.h"
#include "bytecode/assembler.h"
#include "bytecode/opcode.h"

void test_cfg() {
    using namespace virex;
    program p = assemble(".function main 0 1\n    load_local 0\n    push 2\n    lt\n    jz skip\n    push 1\n    print\nskip:\n    push 0\n    print\n    ret\n", "cfg_test");
    control_flow_graph cfg = build_cfg(p.code.data(), p.code.size());
    // one jz is enough to split entry, fallthrough, and exit into separate blocks
    require(cfg.blocks.size() >= 3, "branch should split the function into at least three blocks");
    int entry_idx = cfg.block_index_at(0);
    require(entry_idx >= 0, "found the entry block");
    require(!cfg.blocks[static_cast<std::size_t>(entry_idx)].successors.empty(), "entry block has at least one successor");

    // calls keep their fallthrough edge and gain an edge into the callee entry
    program with_calls = assemble(
        ".function main 0 1\n"
        "    call twice 1\n"
        "    push 1\n"
        "    add\n"
        "    ret\n"
        ".function twice 1 0\n"
        "    load_local 0\n"
        "    push 2\n"
        "    mul\n"
        "    ret\n",
        "cfg_calls");
    control_flow_graph whole = build_cfg(with_calls);
    require(whole.blocks.size() >= 3, "call test has blocks");

    std::uint32_t call_pc = 0;
    {
        std::size_t at = 0;
        while (at < with_calls.code.size()) {
            instruction in = decode(with_calls.code.data(), with_calls.code.size(), at);
            if (in.code == op::call) {
                call_pc = static_cast<std::uint32_t>(at);
                break;
            }
            at += in.size;
        }
    }
    int call_block = whole.block_index_at(call_pc);
    require(call_block >= 0, "found the call block");
    const basic_block& cb = whole.blocks[static_cast<std::size_t>(call_block)];
    require(cb.successors.size() >= 2, "call has fallthrough and callee edges");

    int callee = whole.block_index_at(with_calls.functions[1].entry);
    require(callee >= 0, "callee entry is a block");
    bool into_callee = false;
    for (std::size_t s : cb.successors) {
        if (s == static_cast<std::size_t>(callee)) {
            into_callee = true;
        }
    }
    require(into_callee, "call edge points at callee");

    // the raw overload has no function table, so it only sees fallthrough
    control_flow_graph raw = build_cfg(with_calls.code.data(), with_calls.code.size());
    int raw_call = raw.block_index_at(call_pc);
    require(raw_call >= 0, "raw cfg found the call block");
    require(raw.blocks[static_cast<std::size_t>(raw_call)].successors.size() == 1,
            "raw cfg only keeps call fallthrough");
}
