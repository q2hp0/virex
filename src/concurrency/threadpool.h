#pragma once

#include <functional>
#include <future>
#include <vector>
#include <thread>
#include <queue>
#include <mutex>
#include <condition_variable>
#include <memory>

namespace virex {

// fixed size worker pool, nothing fancy, no work stealing, just a
// shared queue everybody pulls from
class thread_pool {
public:
    explicit thread_pool(std::size_t n_workers);
    ~thread_pool();

    thread_pool(const thread_pool&) = delete;
    thread_pool& operator=(const thread_pool&) = delete;

    template <typename fn>
    auto submit(fn f) -> std::future<decltype(f())> {
        using ret_t = decltype(f());
        // the task is copied into a shared pointer so the queue lambda can outlive this call
        auto task = std::make_shared<std::packaged_task<ret_t()>>(std::move(f));
        std::future<ret_t> fut = task->get_future();

        {
            std::lock_guard<std::mutex> lk(mu_);
            jobs_.push([task]() { (*task)(); });
        }
        cv_.notify_one();
        return fut;
    }

    std::size_t worker_count() const { return workers_.size(); }

private:
    std::vector<std::thread> workers_;
    std::queue<std::function<void()>> jobs_;
    std::mutex mu_;
    std::condition_variable cv_;
    bool stop_ = false;

    void worker_loop();
};

}
// 3am code tbh

