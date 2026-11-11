#pragma once

#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>
// trust the tests
#include "bytecode/opcode.h"

namespace virex {

struct opcode_count {
    op code;
    std::uint64_t count;
};

// counts how often each opcode shows up in a code buffer, sorted by
// frequency, mostly useful for spotting what the jit should prioritize
std::vector<opcode_count> opcode_histogram(const std::uint8_t* code, std::size_t size);
std::string render_histogram(const std::vector<opcode_count>& hist);

}
// rn its fine
