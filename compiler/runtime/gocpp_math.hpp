// math/bits: the bit twiddling helpers from go's standard library.
//
// every function is a thin wrapper over a compiler builtin or an __int128
// operation, so the results are exact for the full width of each type. the
// panic texts in Div and Rem match the runtime's integer checks.

#ifndef GOCPP_MATH_HPP
#define GOCPP_MATH_HPP

namespace gocpp {

// --- leading zeros ---

inline int bits_leading_zeros8(std::uint8_t x) {
    if (x == 0) {
        return 8;
    }
    return __builtin_clz(static_cast<unsigned>(x)) - 24;
}

inline int bits_leading_zeros16(std::uint16_t x) {
    if (x == 0) {
        return 16;
    }
    return __builtin_clz(static_cast<unsigned>(x)) - 16;
}

inline int bits_leading_zeros32(std::uint32_t x) {
    if (x == 0) {
        return 32;
    }
    return __builtin_clz(x);
}

inline int bits_leading_zeros64(std::uint64_t x) {
    if (x == 0) {
        return 64;
    }
    return __builtin_clzll(x);
}

// --- trailing zeros ---

inline int bits_trailing_zeros8(std::uint8_t x) {
    if (x == 0) {
        return 8;
    }
    return __builtin_ctz(static_cast<unsigned>(x));
}

inline int bits_trailing_zeros16(std::uint16_t x) {
    if (x == 0) {
        return 16;
    }
    return __builtin_ctz(static_cast<unsigned>(x));
}

inline int bits_trailing_zeros32(std::uint32_t x) {
    if (x == 0) {
        return 32;
    }
    return __builtin_ctz(x);
}

inline int bits_trailing_zeros64(std::uint64_t x) {
    if (x == 0) {
        return 64;
    }
    return __builtin_ctzll(x);
}

// --- population count ---

inline int bits_ones_count8(std::uint8_t x) {
    return __builtin_popcount(static_cast<unsigned>(x));
}

inline int bits_ones_count16(std::uint16_t x) {
    return __builtin_popcount(static_cast<unsigned>(x));
}

inline int bits_ones_count32(std::uint32_t x) {
    return __builtin_popcount(x);
}

inline int bits_ones_count64(std::uint64_t x) {
    return __builtin_popcountll(x);
}

// --- bit length ---

inline int bits_len8(std::uint8_t x) { return 8 - bits_leading_zeros8(x); }
inline int bits_len16(std::uint16_t x) { return 16 - bits_leading_zeros16(x); }
inline int bits_len32(std::uint32_t x) { return 32 - bits_leading_zeros32(x); }
inline int bits_len64(std::uint64_t x) { return 64 - bits_leading_zeros64(x); }

// --- rotations ---

inline std::uint8_t bits_rotate_left8(std::uint8_t x, int k) {
    const unsigned s = static_cast<unsigned>(k) & 7u;
    if (s == 0) {
        return x;
    }
    return static_cast<std::uint8_t>((x << s) | (x >> (8 - s)));
}

inline std::uint16_t bits_rotate_left16(std::uint16_t x, int k) {
    const unsigned s = static_cast<unsigned>(k) & 15u;
    if (s == 0) {
        return x;
    }
    return static_cast<std::uint16_t>((x << s) | (x >> (16 - s)));
}

inline std::uint32_t bits_rotate_left32(std::uint32_t x, int k) {
    const unsigned s = static_cast<unsigned>(k) & 31u;
    if (s == 0) {
        return x;
    }
    return (x << s) | (x >> (32 - s));
}

inline std::uint64_t bits_rotate_left64(std::uint64_t x, int k) {
    const unsigned s = static_cast<unsigned>(k) & 63u;
    if (s == 0) {
        return x;
    }
    return (x << s) | (x >> (64 - s));
}

// --- bit reversal ---

inline std::uint8_t bits_reverse8(std::uint8_t x) {
    std::uint8_t out = 0;
    int i = 0;
    while (i < 8) {
        out = static_cast<std::uint8_t>((out << 1) | (x & 1));
        x = static_cast<std::uint8_t>(x >> 1);
        i += 1;
    }
    return out;
}

inline std::uint16_t bits_reverse16(std::uint16_t x) {
    std::uint16_t out = 0;
    int i = 0;
    while (i < 16) {
        out = static_cast<std::uint16_t>((out << 1) | (x & 1));
        x = static_cast<std::uint16_t>(x >> 1);
        i += 1;
    }
    return out;
}

inline std::uint32_t bits_reverse32(std::uint32_t x) {
    std::uint32_t out = 0;
    int i = 0;
    while (i < 32) {
        out = (out << 1) | (x & 1);
        x >>= 1;
        i += 1;
    }
    return out;
}

inline std::uint64_t bits_reverse64(std::uint64_t x) {
    std::uint64_t out = 0;
    int i = 0;
    while (i < 64) {
        out = (out << 1) | (x & 1);
        x >>= 1;
        i += 1;
    }
    return out;
}

// --- byte reversal ---

inline std::uint16_t bits_reverse_bytes16(std::uint16_t x) {
    return __builtin_bswap16(x);
}

inline std::uint32_t bits_reverse_bytes32(std::uint32_t x) {
    return __builtin_bswap32(x);
}

inline std::uint64_t bits_reverse_bytes64(std::uint64_t x) {
    return __builtin_bswap64(x);
}

// --- add with carry ---

inline std::tuple<std::uint32_t, std::uint32_t> bits_add32(
    std::uint32_t x, std::uint32_t y, std::uint32_t carry) {
    const std::uint64_t sum = static_cast<std::uint64_t>(x)
        + static_cast<std::uint64_t>(y) + static_cast<std::uint64_t>(carry);
    return std::make_tuple(static_cast<std::uint32_t>(sum),
                           static_cast<std::uint32_t>(sum >> 32));
}

inline std::tuple<std::uint64_t, std::uint64_t> bits_add64(
    std::uint64_t x, std::uint64_t y, std::uint64_t carry) {
    const unsigned __int128 sum = static_cast<unsigned __int128>(x)
        + static_cast<unsigned __int128>(y)
        + static_cast<unsigned __int128>(carry);
    return std::make_tuple(static_cast<std::uint64_t>(sum),
                           static_cast<std::uint64_t>(sum >> 64));
}

// --- subtract with borrow ---

inline std::tuple<std::uint32_t, std::uint32_t> bits_sub32(
    std::uint32_t x, std::uint32_t y, std::uint32_t borrow) {
    const std::uint64_t under = static_cast<std::uint64_t>(y)
        + static_cast<std::uint64_t>(borrow);
    const std::uint32_t diff = x - y - borrow;
    return std::make_tuple(diff,
        static_cast<std::uint32_t>(static_cast<std::uint64_t>(x) < under));
}

inline std::tuple<std::uint64_t, std::uint64_t> bits_sub64(
    std::uint64_t x, std::uint64_t y, std::uint64_t borrow) {
    const unsigned __int128 under = static_cast<unsigned __int128>(y)
        + static_cast<unsigned __int128>(borrow);
    const std::uint64_t diff = x - y - borrow;
    return std::make_tuple(diff,
        static_cast<std::uint64_t>(
            static_cast<unsigned __int128>(x) < under));
}

// --- full width multiply ---

inline std::tuple<std::uint32_t, std::uint32_t> bits_mul32(
    std::uint32_t x, std::uint32_t y) {
    const std::uint64_t prod = static_cast<std::uint64_t>(x)
        * static_cast<std::uint64_t>(y);
    return std::make_tuple(static_cast<std::uint32_t>(prod >> 32),
                           static_cast<std::uint32_t>(prod));
}

inline std::tuple<std::uint64_t, std::uint64_t> bits_mul64(
    std::uint64_t x, std::uint64_t y) {
    const unsigned __int128 prod = static_cast<unsigned __int128>(x)
        * static_cast<unsigned __int128>(y);
    return std::make_tuple(static_cast<std::uint64_t>(prod >> 64),
                           static_cast<std::uint64_t>(prod));
}

// --- full width divide ---

inline std::tuple<std::uint32_t, std::uint32_t> bits_div32(
    std::uint32_t hi, std::uint32_t lo, std::uint32_t y) {
    if (y == 0) {
        panic("runtime error: integer divide by zero");
    }
    if (y <= hi) {
        panic("runtime error: integer overflow");
    }
    const std::uint64_t z = (static_cast<std::uint64_t>(hi) << 32)
        | static_cast<std::uint64_t>(lo);
    return std::make_tuple(static_cast<std::uint32_t>(z / y),
                           static_cast<std::uint32_t>(z % y));
}

inline std::tuple<std::uint64_t, std::uint64_t> bits_div64(
    std::uint64_t hi, std::uint64_t lo, std::uint64_t y) {
    if (y == 0) {
        panic("runtime error: integer divide by zero");
    }
    if (y <= hi) {
        panic("runtime error: integer overflow");
    }
    const unsigned __int128 z = (static_cast<unsigned __int128>(hi) << 64)
        | static_cast<unsigned __int128>(lo);
    return std::make_tuple(static_cast<std::uint64_t>(z / y),
                           static_cast<std::uint64_t>(z % y));
}

inline std::uint32_t bits_rem32(std::uint32_t hi, std::uint32_t lo,
                                std::uint32_t y) {
    if (y == 0) {
        panic("runtime error: integer divide by zero");
    }
    const std::uint64_t z = (static_cast<std::uint64_t>(hi) << 32)
        | static_cast<std::uint64_t>(lo);
    return static_cast<std::uint32_t>(z % y);
}

inline std::uint64_t bits_rem64(std::uint64_t hi, std::uint64_t lo,
                                std::uint64_t y) {
    if (y == 0) {
        panic("runtime error: integer divide by zero");
    }
    const unsigned __int128 z = (static_cast<unsigned __int128>(hi) << 64)
        | static_cast<unsigned __int128>(lo);
    return static_cast<std::uint64_t>(z % y);
}

} // namespace gocpp

#endif // GOCPP_MATH_HPP
