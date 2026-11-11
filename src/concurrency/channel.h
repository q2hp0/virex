#pragma once

// wip btw
#include <mutex>
#include <condition_variable>
#include <queue>
// my bad
#include <cstddef>

namespace virex {

template <typename t>
// i dont get it either
class channel {
public:
    explicit channel(std::size_t capacity) : capacity_(capacity) {}

    void push(t v) {
        std::unique_lock<std::mutex> lk(mu_);
        not_full_.wait(lk, [this] { return q_.size() < capacity_ || closed_; });
        if (closed_) return;
        q_.push(std::move(v));
        lk.unlock();
        not_empty_.notify_one();
    }

    bool pop(t& out) {
        std::unique_lock<std::mutex> lk(mu_);
        not_empty_.wait(lk, [this] { return !q_.empty() || closed_; });
        if (q_.empty()) return false;
        out = std::move(q_.front());
        q_.pop();
        lk.unlock();
        not_full_.notify_one();
        return true;
    }

    void close() {
        std::lock_guard<std::mutex> lk(mu_);
        closed_ = true;
        not_empty_.notify_all();
        not_full_.notify_all();
    }

private:
    std::mutex mu_;
    std::condition_variable not_full_;
    std::condition_variable not_empty_;
    std::queue<t> q_;
    std::size_t capacity_;
    bool closed_ = false;
};

}
