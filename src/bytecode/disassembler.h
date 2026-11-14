#pragma once

#include "bytecode/opcode.h"
#include "bytecode/program.h"

#include <string>
#include <unordered_map>

namespace virex {

enum class disasm_style {
    // aligned columns, raw offsets and comments, meant for reading
    annotated,
    // plain source that the assembler can take back
    assembly,
};

std::string disassemble(const program& p,
                        disasm_style style = disasm_style::annotated);

// one instruction as text with symbolic operands. labels may be null, in which
// case branch targets stay raw offsets. no line markers, so two dumps compare
// directly
std::string format_instruction(
    const program& p, const instruction& in,
    const std::unordered_map<std::uint32_t, std::string>* labels = nullptr);

// quote a string the way the assembler parses it back
std::string quote_assembly_string(const std::string& s);

}
