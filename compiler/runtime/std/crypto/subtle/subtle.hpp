#pragma once

#include <cstddef>
#include <cstdint>

namespace gocpp {

inline int subtle_constant_time_compare(const Slice<std::uint8_t>& x,
                                        const Slice<std::uint8_t>& y) {
    if (x.len != y.len) {
        return 0;
    }
    unsigned char v = 0;
    for (std::size_t i = 0; i < x.len; i++) {
        v |= static_cast<unsigned char>(x[i] ^ y[i]);
    }
    return v == 0 ? 1 : 0;
}

inline int subtle_constant_time_byte_eq(std::uint8_t x, std::uint8_t y) {
    const std::uint32_t diff = static_cast<std::uint32_t>(x) ^ static_cast<std::uint32_t>(y);
    return static_cast<int>((((diff | (0u - diff)) >> 31) ^ 1u) & 1u);
}

inline int subtle_constant_time_eq(std::int32_t x, std::int32_t y) {
    const std::uint32_t ux = static_cast<std::uint32_t>(x);
    const std::uint32_t uy = static_cast<std::uint32_t>(y);
    const std::uint32_t diff = ux ^ uy;
    return static_cast<int>((((diff | (0u - diff)) >> 31) ^ 1u) & 1u);
}

inline void subtle_constant_time_copy(int v, Slice<std::uint8_t> x,
                                      const Slice<std::uint8_t>& y) {
    if (x.len != y.len) {
        panic(std::string("subtle: slices have different lengths"));
    }
    const std::uint8_t mask = static_cast<std::uint8_t>(-v);
    for (std::size_t i = 0; i < x.len; i++) {
        const std::uint8_t x0 = x[i];
        const std::uint8_t y0 = y[i];
        x[i] = static_cast<std::uint8_t>((x0 & static_cast<std::uint8_t>(~mask)) | (y0 & mask));
    }
}

inline int subtle_constant_time_less_or_eq(int x, int y) {
    const std::int32_t x32 = static_cast<std::int32_t>(x);
    const std::int32_t y32 = static_cast<std::int32_t>(y);
    return (x32 <= y32) ? 1 : 0;
}

inline int subtle_constant_time_select(int v, int x, int y) {
    // v must be 0 or 1
    return (~(v - 1) & x) | ((v - 1) & y);
}

} // namespace gocpp
