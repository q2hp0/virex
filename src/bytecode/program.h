#pragma once

#include <algorithm>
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

// maps a bytecode offset back to a line in the original source. only offsets
// where the source line changes are stored, so lookups walk backwards to the
// nearest entry.
struct line_info {
    std::uint32_t offset = 0;
    std::uint32_t line = 0;
};

struct program {
    std::vector<std::uint8_t> code;
    std::vector<function_info> functions;
    std::vector<line_info> lines;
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

    // nearest source line at or before pc, or nullptr when the program has no
    // line table or pc is before the first mapped instruction
    const line_info* line_at(std::uint32_t pc) const {
        if (lines.empty()) {
            return nullptr;
        }
        auto it = std::upper_bound(
            lines.begin(), lines.end(), pc,
            [](std::uint32_t at, const line_info& e) { return at < e.offset; });
        if (it == lines.begin()) {
            return nullptr;
        }
        --it;
        return &*it;
    }
};

} // namespace virex
