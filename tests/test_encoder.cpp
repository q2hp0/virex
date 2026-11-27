#include "test_harness.h"

#include "module/encoder.h"
#include "bytecode/assembler.h"

void test_encoder() {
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

    // the minimum arity has to survive both directions of the conversion,
    // otherwise a defaulted function would verify as a required-arg function
    p = assemble(
        ".function main 0 0\n"
        "    call greet 0\n"
        "    ret\n"
        ".function greet 1 0 0\n"
        "    push_null\n"
        "    ret\n",
        "default_encoder_test");
    m = program_to_vxc(p);
    require_eq(m.functions[1].min_arity, 0, "minimum arity reaches the container");
    back = vxc_to_program(m);
    require_eq(back.functions[1].min_arity, 0, "minimum arity survives the return trip");
}
