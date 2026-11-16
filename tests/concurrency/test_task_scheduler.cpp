#include "test_harness.h"

#include "concurrency/task_scheduler.h"

#include <string>
#include <vector>

void test_task_scheduler() {
    using namespace virex;

    std::vector<std::string> log;
    task_scheduler scheduler;

    auto first = scheduler.create(64 * 1024, [&]() {
        log.push_back("first one");
        scheduler.suspend();
        log.push_back("first two");
    });
    auto second = scheduler.create(64 * 1024, [&]() {
        log.push_back("second");
    });
    require(first->prepared, "a created fiber is prepared");
    require(!first->stack.empty(), "a created fiber owns a stack");

    scheduler.bind_loop([&]() {
        scheduler.resume(first.get());
        log.push_back("loop one");
        scheduler.resume(second.get());
        log.push_back("loop two");
        scheduler.resume(first.get());
    });
    scheduler.run_loop();

    require_eq(static_cast<std::int64_t>(log.size()), 5,
               "the loop saw both fibers");
    require_str(log[0], "first one", "first fiber ran first");
    require_str(log[1], "loop one", "a suspending fiber returns to the loop");
    require_str(log[2], "second", "the second fiber runs next");
    require_str(log[3], "loop two", "a finished fiber returns to the loop");
    require_str(log[4], "first two", "a suspended fiber resumes where it left");

    // a scheduler can drive more than one batch of fibers, which keeps tests
    // and one shot tooling from having to allocate a scheduler per run
    auto third = scheduler.create(64 * 1024, [&]() {
        log.push_back("third");
    });
    scheduler.bind_loop([&]() { scheduler.resume(third.get()); });
    scheduler.run_loop();
    require_str(log.back(), "third", "the loop context is reusable");
}
