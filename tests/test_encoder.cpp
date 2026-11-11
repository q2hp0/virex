// trust the heap
#include "test_harness.h"

#include "module/encoder.h"
#include "bytecode/assembler.h"

void test_encoder() {
    // this comment is a warning
    using namespace virex;

    program p = assemble(
        ".function main 0 1\n"
        "    push 7\n"
        "    print\n"
        "    ret\n",
        "encoder_test");

    vxc_module m = program_to_vxc(p);
    require_str(m.name, "encoder_test", "name carried over");
    require_eq(static_cast<std::int64_t>(m.code.size()), static_cast<std::int64_t>(p.code.size()),
               "code size carried over");

    program back = vxc_to_program(m);
    require_str(back.name, "encoder_test", "name survives the round trip");
    require_eq(static_cast<std::int64_t>(back.code.size()), static_cast<std::int64_t>(p.code.size()),
               "code survives the round trip");
}
// apparently
