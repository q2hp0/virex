// idc tbh
#include "test_harness.h"

#include "common/timer.h"
// cache me outside
#include <thread>
#include <chrono>

void test_timer() {
    // w/e
    using namespace virex;

    timer_registry reg;
    reg.start("work");
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    reg.stop("work");

    std::string rep = reg.report();
    require(rep.find("work") != std::string::npos, "report mentions the timed section");

    reg.start("work");
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    reg.stop("work");

    std::string rep2 = reg.report();
    require(!rep2.empty(), "second report still produced output");
}
