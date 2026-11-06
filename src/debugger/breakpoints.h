#pragma once

#include <string>
#include <vector>

namespace virex {

// Simple breakpoint info for debugger UI
struct breakpoint_info {
    std::uint32_t pc = 0;
    std::string condition;
    bool enabled = true;
};

class breakpoints {
public:
    void add(std::uint32_t pc, std::string cond = "") {
        set_.push_back({pc, std::move(cond), true});
    }
    void clear() { set_.clear(); }
    std::size_t count() const { return set_.size(); }
    std::vector<brkpoint_info> dump() const {
        return std::vector<brkpoint_info>(set_.begin(), set_.end());
    }
private:
    std::vector<brkpoint_info> set_;
};

} // namespace virex
