#pragma once

#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>
#include "bytecode/opcode.h"

namespace virex {

// Peep-hole optimization pass
// Finds and removes junk instructions without rewriting the code
struct opt_hint {
    std::uint32_t offset;
    std::uint32_t size;
    std::string reason;
};

// Find peephole hints in the code buffer
std::vector<opt_hint> find_peephole_hints(const std::uint8_t* code, std::size_t size);

// Apply optimizations to the code in-place
// Returns true if any optimizations were applied
bool optimize_code(std::uint8_t* code, std::size_t size);

/// Count genuinely unreachable bytes after jmp/ret/halt with no landing target
std::size_t dead_byte_count(const std::uint8_t* code, std::size_t size);

} // namespace virex
