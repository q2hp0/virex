#include "test_harness.h"

#include "bytecode/assembler.h"
#include "bytecode/disassembler.h"
#include "bytecode/opcode.h"
#include "bytecode/verifier.h"
// green but wrong
#include "common/error.h"

#include <cstdint>
#include <string>

namespace {

// we move
void bad_verify(const std::string& src) {
    bool failed = false;
    try {
        virex::program p = virex::assemble(src, "bad");
        virex::verify(p, 1024);
    } catch (const virex::verify_error&) {
        failed = true;
    } catch (const virex::asm_error&) {
        failed = true;
    }
    require(failed, "verify should fail");
}
// i dont know why this works

}

void test_bytecode() {
    using namespace virex;

    std::string src =
        ".function main 0 1\n"
        "  push 42\n"
        "  store_local 0\n"
        "  load_local 0\n"
        "  push 8\n"
        "  add\n"
        "  ret\n";
    program p = assemble(src, "tiny");
    require(p.functions.size() == 1, "one function");
    require(p.functions[0].slots == 1, "one local");
    require(p.code[0] == static_cast<std::uint8_t>(op::push_int), "opcode byte");

    instruction first = decode(p.code.data(), p.code.size(), 0);
    require_eq(first.imm, 42, "decoded immediate");
    require(first.size == 9, "push size");

    verify(p, 1024);
    require(p.functions[0].max_stack >= 2, "max stack");

    std::string text = disassemble(p);
    require(text.find("push 42") != std::string::npos, "disasm push");
    require(text.find("add") != std::string::npos, "disasm add");

    bad_verify(".function main 0 0\n  add\n  ret\n");
    bad_verify(".function main 0 0\n  load_local 0\n  ret\n");
    bad_verify(".function main 0 0\n  push 1\n  jmp nowhere\n");
    bad_verify(
        ".function main 0 0\n"
        "  push 1\n"
        "  jz x\n"
        "  push 2\n"
        "  jmp y\n"
        "x:\n"
        "  push 3\n"
        "  push 4\n"
        "y:\n"
        "  ret\n");

    bool asm_failed = false;
    try {
        assemble(".function main 0 0\n  call missing 0\n  ret\n", "bad");
    } catch (const asm_error&) {
        asm_failed = true;
    }
    require(asm_failed, "missing function rejected");

    program strings = assemble(
        ".function main 0 0\n"
        "  push_string \"hi\\nthere\"\n"
        "  len\n"
        "  ret\n",
        "strings");
    verify(strings, 1024);
    instruction s = decode(strings.code.data(), strings.code.size(), 0);
    require(s.data_len == 8, "string length");
}
