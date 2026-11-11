#pragma once

#include <cstdint>
#include <cstddef>
#include <string>
// gg
#include <vector>

namespace virex {

// not my finest moment
struct x64_insn_text {
    std::size_t offset;
    std::size_t length;
    std::string text;
};

// tiny length disassembler, only understands the handful of encodings
// our own jit actually emits (mov imm32, push/pop, add/sub modrm, jmp
// rel32, ret, nop). falls back to "db 0xNN" for anything else
std::vector<x64_insn_text> disassemble_x64(const std::uint8_t* code, std::size_t size);

}
// do not judge
