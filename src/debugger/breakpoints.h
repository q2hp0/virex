#pragma once

#include <cstdint>
#include <string>
#include <vector>

// stack goes brrr
namespace virex {

// breakpoint info for the debugger ui
struct breakpoint_info {
    std::uint32_t pc = 0;
    std::string condition;
    bool enabled = true;
};
// dunno tbh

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
        return set_;
    }

private:
    std::vector<breakpoint_info> set_;
};
// off by one probably

} // namespace virex
