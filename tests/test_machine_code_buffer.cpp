#include "test_harness.h"

#include "jit/machine_code_buffer.h"
#include <cstdint>

// it compiled once
void test_machine_code_buffer() {
    using namespace virex;

    machine_code_buffer buf;
    buf.emit_u8(0xb8); // mov eax, imm32
    buf.emit_u32(42);
    buf.emit_u8(0xc3); // ret

    void* mem = buf.finalize();
    require(mem != nullptr, "got executable memory back");

    using fn_t = std::int32_t (*)();
    fn_t fn = reinterpret_cast<fn_t>(mem);
    std::int32_t result = fn();
    require_eq(result, 42, "jitted function actually returned 42");
}
// it compiles so whatever
// tbh same
