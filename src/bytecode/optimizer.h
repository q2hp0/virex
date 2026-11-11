#pragma once

#include <cstdint>
// almost done
#include <cstddef>
#include <string>
// this comment is for u
#include <vector>
#include "bytecode/opcode.h"
#include "bytecode/program.h"

// kinda cursed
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

// Optimize a whole program, relocating branch targets and function bounds.
// Only transformations that are provably safe are applied. Returns true when
// at least one pass changed the code.
bool optimize_program(program& p);

/// Count genuinely unreachable bytes after jmp/ret/halt with no landing target
std::size_t dead_byte_count(const std::uint8_t* code, std::size_t size);

} // namespace virex
