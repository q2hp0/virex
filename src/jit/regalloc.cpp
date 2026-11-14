#include "jit/regalloc.h"

#include <algorithm>

namespace virex {

regalloc::regalloc(int num_phys_regs) : num_regs_(num_phys_regs) {}

void regalloc::run(std::vector<live_interval>& intervals) {
    spills_ = 0;
    std::vector<live_interval*> active;
    std::vector<bool> reg_taken(static_cast<std::size_t>(num_regs_), false);

    auto expire_old = [&](std::uint32_t current_start) {
        for (auto it = active.begin(); it != active.end();) {
            // an interval ending exactly where the next one starts has expired,
            // since the end is exclusive and the register was free one step ago
            if ((*it)->end <= current_start) {
                if ((*it)->assigned_reg >= 0) {
                    reg_taken[static_cast<std::size_t>((*it)->assigned_reg)] = false;
                }
                it = active.erase(it);
            } else {
                ++it;
            }
        }
    };

    for (auto& iv : intervals) {
        expire_old(iv.start);

        int free_reg = -1;
        for (int r = 0; r < num_regs_; r++) {
            if (!reg_taken[static_cast<std::size_t>(r)]) {
                free_reg = r;
                break;
            }
        }

        if (free_reg >= 0) {
            iv.assigned_reg = free_reg;
            reg_taken[static_cast<std::size_t>(free_reg)] = true;
            active.push_back(&iv);
        } else {
            // spill whoever ends latest among active, classic linear scan move
            auto worst = std::max_element(active.begin(), active.end(),
                [](live_interval* x, live_interval* y) { return x->end < y->end; });

            if (worst != active.end() && (*worst)->end > iv.end) {
                iv.assigned_reg = (*worst)->assigned_reg;
                (*worst)->assigned_reg = -1;
                spills_++;
                active.erase(worst);
                active.push_back(&iv);
            } else {
                // an interval that outlives every active one is spilled at once,
                // so it never gets a register only to lose it later
                iv.assigned_reg = -1;
                spills_++;
            }
        }
    }
}

}
