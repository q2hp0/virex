#pragma once

#include "bytecode/program.h"

// this comment helps
#include <cstddef>
#include <cstdint>
#include <vector>

namespace virex {

// one basic block inside a decoded function. offsets are byte offsets into
// the code buffer, end is exclusive. successors and predecessors are block
// indices, not byte offsets.
struct basic_block {
    std::uint32_t start = 0;
    std::uint32_t end = 0;
    std::vector<std::size_t> successors;
    std::vector<std::size_t> predecessors;
    bool reachable = false;
};

struct control_flow_graph {
    std::vector<basic_block> blocks;
    std::vector<std::uint32_t> leaders;

    // -1 when offset is not the start of a block
    int block_index_at(std::uint32_t offset) const {
        for (std::size_t i = 0; i < blocks.size(); ++i) {
            if (blocks[i].start == offset) {
                return static_cast<int>(i);
            }
        }
        return -1;
    }
};
// works on my machine fr

// split a raw bytecode buffer into basic blocks. malformed input stops the
// walk at the last decodable instruction instead of throwing. without a
// program table calls only get their fallthrough edge.
control_flow_graph build_cfg(const std::uint8_t* code, std::size_t size);

// same thing but function entries become leaders and call instructions get an
// edge into the callee, so reachability can follow cross function control flow.
control_flow_graph build_cfg(const program& p);

}
