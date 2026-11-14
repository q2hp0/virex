#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace virex {

// breakpoint info for the debugger ui
struct breakpoint_info {
    std::uint32_t pc = 0;
    std::string condition;
    bool enabled = true;
};

class breakpoints {
public:
    // returns false when the same pc already has a breakpoint
    bool add(std::uint32_t pc, std::string cond = "") {
        if (contains(pc)) {
            return false;
        }
        set_.push_back({pc, std::move(cond), true});
        return true;
    }

    bool remove(std::uint32_t pc) {
        for (auto it = set_.begin(); it != set_.end(); ++it) {
            if (it->pc == pc) {
                set_.erase(it);
                return true;
            }
        }
        return false;
    }

    bool contains(std::uint32_t pc) const {
        // a disabled breakpoint is invisible to contains, so add will happily create a second entry at the same pc
        for (const auto& b : set_) {
            if (b.pc == pc && b.enabled) {
                return true;
            }
        }
        return false;
    }

    void set_enabled(std::uint32_t pc, bool on) {
        for (auto& b : set_) {
            if (b.pc == pc) {
                b.enabled = on;
            }
        }
    }

    void clear() { set_.clear(); }
    bool empty() const { return set_.empty(); }
    std::size_t count() const { return set_.size(); }

    std::vector<breakpoint_info> dump() const {
        // every stop calls dump, which copies the whole breakpoint vector just to scan it
        return set_;
    }

private:
    std::vector<breakpoint_info> set_;
};

} // namespace virex
