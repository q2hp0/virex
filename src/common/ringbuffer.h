#pragma once

#include <atomic>
#include <cstddef>
#include <vector>

namespace virex {

template <typename t>
class ringbuffer {
public:
    // one slot is always left empty so full and empty do not look identical
    explicit ringbuffer(std::size_t capacity)
        : buf_(capacity + 1), head_(0), tail_(0) {}

    bool push(const t& v) {
        std::size_t h = head_.load(std::memory_order_relaxed);
        std::size_t next = (h + 1) % buf_.size();
        if (next == tail_.load(std::memory_order_acquire)) {
            return false;
        }
        buf_[h] = v;
        head_.store(next, std::memory_order_release);
        return true;
    }

    bool pop(t& out) {
        std::size_t tpos = tail_.load(std::memory_order_relaxed);
        if (tpos == head_.load(std::memory_order_acquire)) {
            return false;
        }
        // copy first, publish the new tail second, or the producer may overwrite the read slot
        out = buf_[tpos];
        tail_.store((tpos + 1) % buf_.size(), std::memory_order_release);
        return true;
    }

    bool empty() const {
        return head_.load(std::memory_order_acquire) == tail_.load(std::memory_order_acquire);
    }

    std::size_t capacity() const { return buf_.size() - 1; }

private:
    std::vector<t> buf_;
    std::atomic<std::size_t> head_;
    std::atomic<std::size_t> tail_;
};

}
