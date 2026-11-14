#include "test_harness.h"

#include "bytecode/assembler.h"
#include "bytecode/disassembler.h"
#include "bytecode/opcode.h"
#include "bytecode/verifier.h"
#include "common/error.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>

namespace {

// both verify and assembly errors count as rejection; the test only cares that nothing runs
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

// assembling the plain disassembly has to reproduce the same program, not just
// something that runs
void round_trip(const std::string& src) {
    using namespace virex;
    program p = assemble(src, "roundtrip");
    verify(p, 1 << 16);
    std::string text = disassemble(p, disasm_style::assembly);
    program q;
    try {
        q = assemble(text, "roundtrip-dump");
        verify(q, 1 << 16);
    } catch (const asm_error& e) {
        require(false, std::string("round trip assembly failed: ") + e.what() +
                           "\n" + text);
        return;
    } catch (const verify_error& e) {
        require(false, std::string("round trip verify failed: ") + e.what() +
                           "\n" + text);
        return;
    }
    require_str(p.name, q.name, "round trip name");
    require_eq(static_cast<std::int64_t>(p.global_count),
               static_cast<std::int64_t>(q.global_count),
               "round trip globals");
    require_eq(static_cast<std::int64_t>(p.code.size()),
               static_cast<std::int64_t>(q.code.size()),
               "round trip code size");
    require(p.code.size() == q.code.size() &&
                std::memcmp(p.code.data(), q.code.data(), p.code.size()) == 0,
            "round trip code bytes");
    require_eq(static_cast<std::int64_t>(p.functions.size()),
               static_cast<std::int64_t>(q.functions.size()),
               "round trip function count");
    require_eq(static_cast<std::int64_t>(p.lines.size()),
               static_cast<std::int64_t>(q.lines.size()),
               "round trip line count");
    for (std::size_t i = 0; i < p.lines.size() && i < q.lines.size(); ++i) {
        require_eq(p.lines[i].offset, q.lines[i].offset,
                   "round trip line offset");
        require_eq(p.lines[i].line, q.lines[i].line, "round trip line number");
    }
    for (std::size_t i = 0; i < p.functions.size() && i < q.functions.size();
         ++i) {
        const function_info& a = p.functions[i];
        const function_info& b = q.functions[i];
        require_str(a.name, b.name, "round trip function name");
        require_eq(a.arity, b.arity, "round trip arity");
        require_eq(a.locals, b.locals, "round trip locals");
        require_eq(a.slots, b.slots, "round trip slots");
        require_eq(a.entry, b.entry, "round trip entry");
        require_eq(a.end, b.end, "round trip end");
        require_eq(a.max_stack, b.max_stack, "round trip max stack");
    }
    require_eq(static_cast<std::int64_t>(p.structs.size()),
               static_cast<std::int64_t>(q.structs.size()),
               "round trip struct count");
    for (std::size_t i = 0; i < p.structs.size() && i < q.structs.size();
         ++i) {
        require_str(p.structs[i].name, q.structs[i].name,
                    "round trip struct name");
        require_eq(static_cast<std::int64_t>(p.structs[i].fields.size()),
                   static_cast<std::int64_t>(q.structs[i].fields.size()),
                   "round trip field count");
        for (std::size_t j = 0;
             j < p.structs[i].fields.size() &&
             j < q.structs[i].fields.size();
             ++j) {
            require_str(p.structs[i].fields[j], q.structs[i].fields[j],
                        "round trip field name");
        }
        // member ids can be renumbered, so methods are matched by name
        for (std::size_t m = 0; m < p.members.size(); ++m) {
            std::uint16_t pfn = p.structs[i].method_index[m];
            if (pfn == std::numeric_limits<std::uint16_t>::max()) {
                continue;
            }
            auto it = std::find(q.members.begin(), q.members.end(),
                                p.members[m]);
            require(it != q.members.end(), "round trip method member");
            if (it == q.members.end()) {
                continue;
            }
            std::size_t qm = static_cast<std::size_t>(it - q.members.begin());
            require(qm < q.structs[i].method_index.size(),
                    "round trip method index");
            if (qm >= q.structs[i].method_index.size()) {
                continue;
            }
            std::uint16_t qfn = q.structs[i].method_index[qm];
            require(qfn != std::numeric_limits<std::uint16_t>::max(),
                    "round trip method exists");
            if (qfn == std::numeric_limits<std::uint16_t>::max()) {
                continue;
            }
            require(pfn < p.functions.size() && qfn < q.functions.size(),
                    "round trip method function");
            if (pfn < p.functions.size() && qfn < q.functions.size()) {
                require_str(p.functions[pfn].name, q.functions[qfn].name,
                            "round trip method body");
            }
        }
    }
}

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

    // each of these is a different way to make the verifier look at the same empty stack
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

    round_trip(
        ".name \"round \\\"trip\\\" \\\\ path\"\n"
        ".globals 3\n"
        ".struct \"Point\" 2 \"x\" \"y\"\n"
        ".struct \"Box\" 1 \"inner\"\n"
        ".method \"Point\" \"norm\" point_norm\n"
        ".method \"Box\" \"open\" box_open\n"
        ".function __entry 0 0\n"
        "  push_null\n"
        "  ret\n"
        ".function point_norm 1 0\n"
        ".line 7\n"
        "  load_local 0\n"
        "  load_field \"x\"\n"
        "  load_local 0\n"
        "  load_field \"y\"\n"
        "  add\n"
        "  ret\n"
        ".function box_open 1 0\n"
        "  load_local 0\n"
        "  load_field \"inner\"\n"
        "  ret\n"
        ".function main 0 2\n"
        ".line 11\n"
        "  push 3\n"
        "  push 4\n"
        "  new_struct \"Point\" 2\n"
        "  store_local 0\n"
        "  load_local 0\n"
        "  call_method \"norm\" 0\n"
        "  pop\n"
        "  load_local 0\n"
        "  call_member \"open\" 0\n"
        "  pop\n"
        "  push_real 0.1\n"
        "  pop\n"
        "  push_real_bits 0x7ff0000000000000\n"
        "  pop\n"
        "  push_real_bits 0x7ff8000000000001\n"
        "  pop\n"
        "  push_string \"line\\nquote\\\"slash\\\\nul\\0end\"\n"
        "  pop\n"
        "  make_function \"point_norm\"\n"
        "  pop\n"
        "  push 1\n"
        "  jz skip\n"
        "  push 2\n"
        "  jmp done\n"
        "skip:\n"
        "  push 3\n"
        "done:\n"
        "  pop\n"
        "  push_real 1.0\n"
        "  call_native \"sin\" 1\n"
        "  ret\n");

    // nan and inf survive the plain form even though strtod refuses them
    program special = assemble(
        ".function main 0 0\n"
        "  push_real_bits 0x7ff8000000000001\n"
        "  ret\n",
        "special");
    verify(special, 1024);
    std::string special_text =
        disassemble(special, disasm_style::assembly);
    require(special_text.find("push_real_bits 0x7ff8000000000001") !=
                std::string::npos,
            "non finite real uses raw bits");
}
