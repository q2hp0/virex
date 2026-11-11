#include "test_harness.h"

#include "diagnostics/stacktrace.h"
#include <string>

void test_diagnostics() {
    using namespace virex;

    call_trace t;
    require_eq(static_cast<std::int64_t>(t.depth()), 0, "starts empty");

    t.push_frame("main", 0);
    t.push_frame("fib", 12);
    require_eq(static_cast<std::int64_t>(t.depth()), 2, "two frames pushed");

    std::string rendered = t.render();
    require(rendered.find("fib") != std::string::npos, "trace mentions fib");
    require(rendered.find("main") != std::string::npos, "trace mentions main");
    t.pop_frame();
    require_eq(static_cast<std::int64_t>(t.depth()), 1, "popped back to one frame");
} 
// future me problem
// i dont get it either
