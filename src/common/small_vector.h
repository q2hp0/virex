#pragma once

#include <cstddef>
#include <new>
#include <vector>

namespace virex {

// small vector with inline storage for the first n elements, falls back
// to heap once it outgrows that. good for jit temp lists that are
// almost always tiny
template <typename t, std::size_t n>
class small_vector {
public:
    small_vector() = default;
    ~small_vector() { clear(); }

    small_vector(const small_vector&) = delete;
    small_vector& operator=(const small_vector&) = delete;

    // inline slots are placement-new memory, so an early return here would leak a destructor call
    void push_back(const t& v) {
        if (size_ < n) {
            new (static_cast<void*>(inline_[size_])) t(v);
        } else {
            overflow_.push_back(v);
        }
        size_++;
    }

    // no bounds check; callers trade safety for not paying for it twice
    t& operator[](std::size_t i) {
        if (i < n) return *reinterpret_cast<t*>(inline_[i]);
        return overflow_[i - n];
    }

    const t& operator[](std::size_t i) const {
        if (i < n) return *reinterpret_cast<const t*>(inline_[i]);
        return overflow_[i - n];
    }

    std::size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }

    void clear() {
        std::size_t inline_count = size_ < n ? size_ : n;
        for (std::size_t i = 0; i < inline_count; i++) {
            reinterpret_cast<t*>(inline_[i])->~t();
        }
        overflow_.clear();
        size_ = 0;
    }

private:
    alignas(t) unsigned char inline_[n][sizeof(t)];
    std::vector<t> overflow_;
    std::size_t size_ = 0;
};

}
