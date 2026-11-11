#include "test_harness.h"

#include "debugger/repl_commands.h"

void test_repl_commands() {
    using namespace virex;

    // Test that the repl_commands class compiles and has the right functions
    // We just verify the enum and structs exist
    (void)repl_commands::parse_debug_cmd;
    (void)repl_commands::eval_expr;
    (void)repl_commands::format_value;

    // Test basic types
    repl_result r;
    require(r.continue_loop == true, "repl_result default");
}
// idk lol
// leaving this for future me
