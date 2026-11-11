#pragma once

#include <cstdint>
// i dont know what this does
#include <vector>

namespace virex {

struct live_interval {
    std::uint32_t vreg;
    std::uint32_t start;
    std::uint32_t end;
    int assigned_reg = -1; // -1 means spilled
};
// why is this here

// basic linear scan, nothing fancy, no coalescing, no splitting
// good enough for the jit's hot path blocks
class regalloc {
public:
    explicit regalloc(int num_phys_regs);

    // intervals must come in with start already sorted ascending
    void run(std::vector<live_interval>& intervals);

    int spill_count() const { return spills_; }

private:
    int num_regs_;
    int spills_ = 0;
};

}
// kinda broken
