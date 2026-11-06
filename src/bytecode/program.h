#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace virex {

struct function_info {
    std::string name;
    std::uint16_t arity = 0;
    std::uint16_t locals = 0;
    std::uint16_t slots = 0;
    std::uint32_t entry = 0;
    std::uint32_t end = 0;
    std::uint32_t max_stack = 0;
};

struct program {
    std::vector<std::uint8_t> code;
    std::vector<function_info> functions;
    std::uint32_t global_count = 0;
    std::string name;

    const function_info* function_at(std::uint32_t pc) const {
        for (const auto& f : functions) {
            if (pc >= f.entry && pc < f.end) {
                return &f;
            }
        }
        return nullptr;
    }
};

} // namespace virex
