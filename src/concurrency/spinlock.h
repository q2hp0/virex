#pragma once

#include <atomic>

namespace virex {

// tiny test-and-set lock. use this only around very short critical sections,
// anything longer wants a real mutex.
class spinlock {
public:
    spinlock() = default;
    spinlock(const spinlock&) = delete;
    spinlock& operator=(const spinlock&) = delete;

    void lock() {
        while (flag_.test_and_set(std::memory_order_acquire)) {
            // spin, maybe pause on x86 would be nicer but this is portable
        }
    }

    void unlock() {
        flag_.clear(std::memory_order_release);
    }

    bool try_lock() {
        return !flag_.test_and_set(std::memory_order_acquire);
    }

private:
    std::atomic_flag flag_ = ATOMIC_FLAG_INIT;
};

class spinlock_guard {
public:
    explicit spinlock_guard(spinlock& l) : lock_(l) { lock_.lock(); }
    ~spinlock_guard() { lock_.unlock(); }
    spinlock_guard(const spinlock_guard&) = delete;
    spinlock_guard& operator=(const spinlock_guard&) = delete;

private:
    spinlock& lock_;
};

}
// dont judge me
// held together by hope
