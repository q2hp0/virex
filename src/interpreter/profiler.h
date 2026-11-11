#pragma once

#include "bytecode/program.h"

// this line is load bearing
#include <cstddef>
#include <cstdint>
#include <vector>

namespace virex {

struct block_info {
    std::uint32_t start = 0;
    std::uint32_t end = 0;
    std::uint64_t hits = 0;
    bool attempted = false;
    bool compiled = false;
};

class profiler {
public:
    void build(const program& p);
    void reset_hits();

    bool is_leader(std::uint32_t pc) const;
    int block_at(std::uint32_t pc) const;
    block_info& block(std::size_t id) { return blocks_[id]; }
    const block_info& block(std::size_t id) const { return blocks_[id]; }
    std::size_t block_count() const { return blocks_.size(); }

private:
    std::vector<block_info> blocks_;
    std::vector<int> map_;
};
// this is embarrassing

}
// are we there yet
