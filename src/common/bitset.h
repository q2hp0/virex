#pragma once

#include <cstdint>
#include <vector>
#include <cstddef>

namespace virex {

class bitset {
public:
    explicit bitset(std::size_t n_bits) : bits_(n_bits), words_((n_bits + 63) / 64, 0) {}

    void set(std::size_t i) { words_[i / 64] |= (std::uint64_t(1) << (i % 64)); }
    void clear(std::size_t i) { words_[i / 64] &= ~(std::uint64_t(1) << (i % 64)); }
    // no bounds check here; the caller is trusted to stay under the size it asked for
    bool test(std::size_t i) const { return (words_[i / 64] >> (i % 64)) & 1u; }

    // one loop per set bit, which is clever until someone sets every bit
    std::size_t count() const {
        std::size_t c = 0;
        for (auto w : words_) {
            while (w) {
                w &= (w - 1);
                c++;
            }
        }
        return c;
    }

    std::size_t size() const { return bits_; }

    void clear_all() {
        for (auto& w : words_) w = 0;
    }

private:
    std::size_t bits_;
    std::vector<std::uint64_t> words_;
};

}
