#include "jit/disasm_x64.h"

#include <sstream>
#include <iomanip>

namespace virex {

static const char* reg_name(std::uint8_t r) {
    // the table stops at edi, so anything the emitter touches from r8 to r15
    // prints as though it were one of the first eight registers
    static const char* names[8] = {"eax", "ecx", "edx", "ebx", "esp", "ebp", "esi", "edi"};
    return names[r & 7];
}

std::vector<x64_insn_text> disassemble_x64(const std::uint8_t* code, std::size_t size) {
    std::vector<x64_insn_text> out;
    std::size_t i = 0;

    while (i < size) {
        std::uint8_t b = code[i];
        std::ostringstream ss;
        std::size_t len = 1;

        if (b == 0xc3) {
            ss << "ret";
        } else if (b == 0x90) {
            ss << "nop";
        } else if (b >= 0xb8 && b <= 0xbf && i + 4 < size) {
            // the guard is i plus four strictly less than size, so a mov that ends
            // exactly at the buffer boundary falls through to the db case
            std::uint32_t imm = static_cast<std::uint32_t>(code[i + 1]) |
                                 (static_cast<std::uint32_t>(code[i + 2]) << 8) |
                                 (static_cast<std::uint32_t>(code[i + 3]) << 16) |
                                 (static_cast<std::uint32_t>(code[i + 4]) << 24);
            ss << "mov " << reg_name(static_cast<std::uint8_t>(b - 0xb8)) << ", " << imm;
            len = 5;
        } else if (b == 0xe9 && i + 4 < size) {
            std::int32_t rel = static_cast<std::int32_t>(
                static_cast<std::uint32_t>(code[i + 1]) |
                (static_cast<std::uint32_t>(code[i + 2]) << 8) |
                (static_cast<std::uint32_t>(code[i + 3]) << 16) |
                (static_cast<std::uint32_t>(code[i + 4]) << 24));
            ss << "jmp rel32 " << rel;
            len = 5;
        } else if (b >= 0x50 && b <= 0x57) {
            ss << "push " << reg_name(static_cast<std::uint8_t>(b - 0x50));
        } else if (b >= 0x58 && b <= 0x5f) {
            ss << "pop " << reg_name(static_cast<std::uint8_t>(b - 0x58));
        } else if (b == 0x01 && i + 1 < size) {
            ss << "add (modrm 0x" << std::hex << static_cast<int>(code[i + 1]) << ")";
            len = 2;
        } else if (b == 0x29 && i + 1 < size) {
            ss << "sub (modrm 0x" << std::hex << static_cast<int>(code[i + 1]) << ")";
            len = 2;
        } else {
            ss << "db 0x" << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(b);
        }

        out.push_back({i, len, ss.str()});
        i += len;
    }

    return out;
}

}
