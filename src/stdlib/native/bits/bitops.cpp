#include "stdlib/native/bits/bitops.h"

namespace virex {
namespace bits {

int popcount(std::uint64_t x) {
    return __builtin_popcountll(x);
}

int clz(std::uint64_t x) {
    // the language keeps ints in a signed 63-bit payload, so the usable word
    // here is the low 62 bits and leading zeros are counted against that width.
    return x == 0 ? 62 : __builtin_clzll(x) - 2;
}

int ctz(std::uint64_t x) {
    return x == 0 ? 62 : __builtin_ctzll(x);
}

std::uint64_t rotl(std::uint64_t x, int amount) {
    constexpr int width = 62;
    const int shift = amount % width;
    if (shift == 0) {
        return x;
    }
    return ((x << shift) | (x >> (width - shift))) &
           ((1ull << width) - 1);
}

std::uint64_t rotr(std::uint64_t x, int amount) {
    constexpr int width = 62;
    const int shift = amount % width;
    if (shift == 0) {
        return x;
    }
    return ((x >> shift) | (x << (width - shift))) &
           ((1ull << width) - 1);
}

std::uint64_t bswap16(std::uint64_t x) {
    return ((x & 0xffu) << 8) | ((x >> 8) & 0xffu);
}

std::uint64_t bswap32(std::uint64_t x) {
    return ((x & 0x000000ffu) << 24) | ((x & 0x0000ff00u) << 8) |
           ((x & 0x00ff0000u) >> 8) | ((x & 0xff000000u) >> 24);
}

std::uint64_t bswap64(std::uint64_t x) {
    return ((x & 0x00000000000000ffull) << 56) |
           ((x & 0x000000000000ff00ull) << 40) |
           ((x & 0x0000000000ff0000ull) << 24) |
           ((x & 0x00000000ff000000ull) << 8) |
           ((x & 0x000000ff00000000ull) >> 8) |
           ((x & 0x0000ff0000000000ull) >> 24) |
           ((x & 0x00ff000000000000ull) >> 40) |
           ((x & 0xff00000000000000ull) >> 56);
}

namespace {

std::string pack(std::uint64_t x, int width) {
    std::string out;
    out.reserve(static_cast<std::size_t>(width));
    for (int i = width - 1; i >= 0; --i) {
        out.push_back(static_cast<char>((x >> (i * 8)) & 0xffu));
    }
    return out;
}

} // namespace

std::string pack16(std::uint64_t x) {
    return pack(x, 2);
}

std::string pack32(std::uint64_t x) {
    return pack(x, 4);
}

std::string pack64(std::uint64_t x) {
    return pack(x, 8);
}

std::uint64_t unpack(const std::string& bytes, std::size_t offset,
                     std::size_t width) {
    std::uint64_t out = 0;
    for (std::size_t i = 0; i < width; ++i) {
        out = (out << 8) |
              static_cast<unsigned char>(bytes[offset + i]);
    }
    return out;
}

} // namespace bits
} // namespace virex
