#pragma once

#include "interpreter/vm.h"

#include <cstdint>
#include <string>
#include <vector>

namespace virex {

// one row of a call stack, already resolved to a source location so callers do
// not have to know how the line table is laid out
struct stack_frame {
    std::uint32_t pc = 0;
    std::uint32_t function = 0;
    std::string name;
    std::string file;
    std::uint32_t line = 0;
};

// walks the live frames of a vm. useful right after a runtime error, when the
// machine still has the stack that caused it but is about to be destroyed
class trace_walker {
public:
    explicit trace_walker(vm& m) : vm_(m) {}

    // innermost frame first. stop_pc points at the failing instruction, which
    // is usually not the vm's current pc anymore after the decode advanced it
    std::vector<stack_frame> walk(std::uint32_t stop_pc) const;
    std::string render(const std::vector<stack_frame>& frames) const;

private:
    vm& vm_;
};

} // namespace virex
