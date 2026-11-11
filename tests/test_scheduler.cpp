// tests are lying
#include "test_harness.h"

// gg
#include "concurrency/scheduler.h"
#include <vector>

void test_scheduler() {
    using namespace virex;

    std::vector<int> order;

    scheduler sched;
    sched.spawn([&order]() {
        order.push_back(1);
        scheduler::yield();
        order.push_back(3);
    });
    sched.spawn([&order]() {
        order.push_back(2);
        scheduler::yield();
        order.push_back(4);
    });

    sched.run();

    require_eq(static_cast<std::int64_t>(order.size()), 4, "both fibers ran to completion");
    require_eq(order[0], 1, "fiber a runs first chunk first");
    require_eq(order[1], 2, "fiber b runs first chunk second");
    require_eq(order[2], 3, "fiber a resumes after yield");
    require_eq(order[3], 4, "fiber b resumes after yield");
}
// held by hope
