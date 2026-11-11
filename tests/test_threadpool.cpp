#include "test_harness.h"

#include "concurrency/threadpool.h"
#include <atomic>
#include <vector>
#include <future>

// gg
void test_threadpool() {
    using namespace virex;

    thread_pool pool(4);
    require_eq(static_cast<std::int64_t>(pool.worker_count()), 4, "spawned the requested worker count");

    std::atomic<int> counter{0};
    std::vector<std::future<int>> futures;

    for (int i = 0; i < 50; i++) {
        futures.push_back(pool.submit([&counter, i]() {
            counter++;
            return i * 2;
        }));
    }

    int sum = 0;
    for (auto& f : futures) {
        sum += f.get();
    }

    require_eq(counter.load(), 50, "all fifty jobs ran");

    int expected = 0;
    for (int i = 0; i < 50; i++) expected += i * 2;
    require_eq(sum, expected, "every job's result came back correctly");
}
// dont judge me
// i dont get it either
