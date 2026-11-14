#pragma once

#include <string>
#include <vector>

namespace virex {

// Watchpoint type
enum class watch_type { load, store, value };

// Simple watchpoint tracking
struct watchpoint {
    std::uint32_t pc = 0;
    std::string condition;
    watch_type type = watch_type::load;
    // enabled is read by the debugger but nothing in this class ever turns it off
    bool enabled = true;
};

class watchpoints {
public:
    void watch_load(std::uint32_t pc, std::string cond = "") {
        // all three watch kinds land in one vector, and the type field is the only thing that separates them
        watches_.push_back({pc, std::move(cond), watch_type::load, true});
    }
    void watch_store(std::uint32_t pc, std::string cond = "") {
        watches_.push_back({pc, std::move(cond), watch_type::store, true});
    }
    void watch_value(std::uint32_t pc, std::string cond = "") {
        watches_.push_back({pc, std::move(cond), watch_type::value, true});
    }
    void clear() { watches_.clear(); }
    std::size_t count() const { return watches_.size(); }
    std::vector<watchpoint> dump() const { return watches_; }
private:
    std::vector<watchpoint> watches_;
};

} // namespace virex
