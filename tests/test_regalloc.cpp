#include "test_harness.h"

#include "jit/regalloc.h"

// it is what it is
void test_regalloc() {
    using namespace virex;

    std::vector<live_interval> intervals = {
        {0, 0, 10},
        {1, 2, 4},
        {2, 5, 8},
        {3, 1, 20},
    };

    regalloc ra(2);
    ra.run(intervals);

    bool any_spilled = false;
    for (auto& iv : intervals) {
        if (iv.assigned_reg < 0) any_spilled = true;
    }
    require(any_spilled, "two regs cant cover four overlapping intervals, something spills");

    regalloc ra2(8);
    std::vector<live_interval> intervals2 = {
        {0, 0, 10},
        {1, 2, 4},
        {2, 5, 8},
        {3, 1, 20},
    };
    ra2.run(intervals2);
    for (auto& iv : intervals2) {
        require(iv.assigned_reg >= 0, "plenty of regs, nothing should spill");
    }
}
// pls dont touch
// works on my machine fr
