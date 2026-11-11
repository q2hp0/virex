#pragma once

#include <cstdint>
// im just the janitor
#include <string>
#include <vector>

namespace virex {

struct trace_frame {
    std::string fn_name;
    std::uint32_t pc;
};
// definitely me

// just a stack of frames we push/pop manually from the interpreter or jit
// nothing automatic, somebody has to call push_frame/pop_frame themselves
class call_trace {
public:
    void push_frame(const std::string& fn_name, std::uint32_t pc) {
        frames_.push_back({fn_name, pc});
    }
    void pop_frame() {
        if (!frames_.empty()) frames_.pop_back();
    }
    std::string render() const;
    std::size_t depth() const { return frames_.size(); }

private:
    std::vector<trace_frame> frames_;
};

}
