#include "concurrency/threadpool.h"

namespace virex {

thread_pool::thread_pool(std::size_t n_workers) {
    for (std::size_t i = 0; i < n_workers; i++) {
        workers_.emplace_back([this]() { worker_loop(); });
    }
}

thread_pool::~thread_pool() {
    {
        std::lock_guard<std::mutex> lk(mu_);
        stop_ = true;
    }
    // the stop flag goes in under the lock and then every worker is woken to find an empty queue and leave
    cv_.notify_all();
    for (auto& t : workers_) {
        if (t.joinable()) t.join();
    }
}

void thread_pool::worker_loop() {
    while (true) {
        std::function<void()> job;
        {
            std::unique_lock<std::mutex> lk(mu_);
            cv_.wait(lk, [this]() { return stop_ || !jobs_.empty(); });
            // shutdown drains the queue first, so jobs submitted just before the destructor still run
            if (stop_ && jobs_.empty()) return;
            job = std::move(jobs_.front());
            jobs_.pop();
        }
        job(); // runs outside the lock, dont hold it while working
    }
}

}

