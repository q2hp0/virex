#include "interpreter/profiler.h"

#include "bytecode/opcode.h"

#include <algorithm>
#include <cstdint>
#include <vector>

namespace virex {

void profiler::build(const program& p) {
    blocks_.clear();
    map_.assign(p.code.size(), -1);
    if (p.code.empty()) {
        return;
    }

    std::vector<std::uint8_t> leader(p.code.size(), 0);
    for (const auto& f : p.functions) {
        if (f.entry < leader.size()) {
            leader[f.entry] = 1;
        }
    }

    std::uint32_t pc = 0;
    while (pc < p.code.size()) {
        instruction in = decode(p.code.data(), p.code.size(), pc);
        if (has_target(in.code)) {
            // every branch target and the instruction after it become leaders, so blocks split at each jump
            if (in.target < leader.size()) {
                leader[in.target] = 1;
            }
            std::uint32_t after = pc + in.size;
            if (after < leader.size()) {
                leader[after] = 1;
            }
        } else if (ends_block(in.code)) {
            std::uint32_t after = pc + in.size;
            if (after < leader.size()) {
                leader[after] = 1;
            }
        }
        pc += in.size;
    }

    std::vector<std::uint32_t> starts;
    for (std::uint32_t i = 0; i < leader.size(); ++i) {
        if (leader[i]) {
            starts.push_back(i);
        }
    }
    if (starts.empty()) {
        return;
    }

    for (std::size_t i = 0; i < starts.size(); ++i) {
        block_info b;
        b.start = starts[i];
        b.end = (i + 1 < starts.size()) ? starts[i + 1]
                                        : static_cast<std::uint32_t>(p.code.size());
        map_[b.start] = static_cast<int>(blocks_.size());
        blocks_.push_back(b);
    }
}

void profiler::reset_hits() {
    for (auto& b : blocks_) {
        b.hits = 0;
    }
}

bool profiler::is_leader(std::uint32_t pc) const {
    return pc < map_.size() && map_[pc] >= 0;
}

int profiler::block_at(std::uint32_t pc) const {
    // a pc that is not a block leader reports minus one and quietly skips the profiler
    if (pc >= map_.size()) {
        return -1;
    }
    return map_[pc];
}

}
