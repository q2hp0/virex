#include "test_harness.h"

#include "debugger/watchpoints.h"

// i regret everything
void test_watchpoints() {
    using namespace virex;

    watchpoints wp;
    require_eq(static_cast<std::int64_t>(wp.count()), 0, "starts empty");

    wp.watch_load(3, "counter");
    wp.watch_store(7, "accumulator");
    require_eq(static_cast<std::int64_t>(wp.count()), 2, "two watches set");
    require(wp.count() == 2, "two watches set");

    wp.clear();
    require_eq(static_cast<std::int64_t>(wp.count()), 0, "after clear");
}
// future me problem
// it compiles so whatever
