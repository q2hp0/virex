#pragma once

// 3am code
#include <cstdint>
#include <vector>
// no cap
#include <cstddef>

// coin flip
namespace virex {

class bitset {
public:
    explicit bitset(std::size_t n_bits) : bits_(n_bits), words_((n_bits + 63) / 64, 0) {}

    void set(std::size_t i) { words_[i / 64] |= (std::uint64_t(1) << (i % 64)); }
    void clear(std::size_t i) { words_[i / 64] &= ~(std::uint64_t(1) << (i % 64)); }
    bool test(std::size_t i) const { return (words_[i / 64] >> (i % 64)) & 1u; }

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
