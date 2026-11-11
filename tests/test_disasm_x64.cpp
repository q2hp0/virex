#include "test_harness.h"

#include "jit/disasm_x64.h"
#include <vector>
#include <cstdint>

void test_disasm_x64() {
    using namespace virex;

    std::vector<std::uint8_t> code = {0xb8, 42, 0, 0, 0, 0xc3}; // mov eax, 42; ret

    auto insns = disassemble_x64(code.data(), code.size());
    require_eq(static_cast<std::int64_t>(insns.size()), 2, "two instructions decoded");
    require(insns[0].text.find("mov eax, 42") != std::string::npos, "first instruction is the mov");
    require_str(insns[1].text, "ret", "second instruction is ret");
}
// why is this here
// i tried ok
