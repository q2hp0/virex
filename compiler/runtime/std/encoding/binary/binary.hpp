#ifndef GOCPP_STD_ENCODING_BINARY_BINARY_HPP
#define GOCPP_STD_ENCODING_BINARY_BINARY_HPP

// encoding/binary primitive helpers for c++ emitted by the go to c++ compiler.
// higher-level Read/Write/Size support lives in gocpp_binary.hpp.

#include <cstddef>
#include <cstdint>
#include <tuple>

namespace gocpp {

// encoding/binary. the little and big endian byte orders share one reader and
// one writer. a slice that is too short panics, matching go's index check.
inline void binary_need(const Slice<std::uint8_t>& b, std::size_t width) {
    if (b.buf == nullptr || b.len < width) {
        panic("runtime error: index out of range");
    }
}

inline std::uint16_t binary_uint16(const Slice<std::uint8_t>& b, bool big) {
    binary_need(b, 2);
    const std::uint16_t b0 = b[0];
    const std::uint16_t b1 = b[1];
    return big ? static_cast<std::uint16_t>((b0 << 8) | b1)
               : static_cast<std::uint16_t>((b1 << 8) | b0);
}

inline std::uint32_t binary_uint32(const Slice<std::uint8_t>& b, bool big) {
    binary_need(b, 4);
    const std::uint32_t b0 = b[0];
    const std::uint32_t b1 = b[1];
    const std::uint32_t b2 = b[2];
    const std::uint32_t b3 = b[3];
    if (big) {
        return (b0 << 24) | (b1 << 16) | (b2 << 8) | b3;
    }
    return (b3 << 24) | (b2 << 16) | (b1 << 8) | b0;
}

inline std::uint64_t binary_uint64(const Slice<std::uint8_t>& b, bool big) {
    binary_need(b, 8);
    std::uint64_t out = 0;
    int i = 0;
    while (i < 8) {
        const unsigned at = big ? static_cast<unsigned>(i)
                                : static_cast<unsigned>(7 - i);
        out = (out << 8) | static_cast<std::uint64_t>(b[at]);
        i += 1;
    }
    return out;
}

inline void binary_put_uint16(Slice<std::uint8_t> b, std::uint16_t v,
                              bool big) {
    binary_need(b, 2);
    if (big) {
        b[0] = static_cast<std::uint8_t>(v >> 8);
        b[1] = static_cast<std::uint8_t>(v);
    } else {
        b[0] = static_cast<std::uint8_t>(v);
        b[1] = static_cast<std::uint8_t>(v >> 8);
    }
}

inline void binary_put_uint32(Slice<std::uint8_t> b, std::uint32_t v,
                              bool big) {
    binary_need(b, 4);
    int i = 0;
    while (i < 4) {
        const unsigned shift = big ? static_cast<unsigned>(24 - 8 * i)
                                   : static_cast<unsigned>(8 * i);
        b[i] = static_cast<std::uint8_t>(v >> shift);
        i += 1;
    }
}

inline void binary_put_uint64(Slice<std::uint8_t> b, std::uint64_t v,
                              bool big) {
    binary_need(b, 8);
    int i = 0;
    while (i < 8) {
        const unsigned shift = big ? static_cast<unsigned>(56 - 8 * i)
                                   : static_cast<unsigned>(8 * i);
        b[i] = static_cast<std::uint8_t>(v >> shift);
        i += 1;
    }
}

// the variable length integer encodings follow go's encoding/binary step for
// step, including the negative n returned by Uvarint on overflow or truncation.
inline std::int64_t binary_put_uvarint(Slice<std::uint8_t> buf,
                                       std::uint64_t x) {
    std::int64_t i = 0;
    while (x >= 0x80) {
        buf[i] = static_cast<std::uint8_t>(x | 0x80);
        x >>= 7;
        i += 1;
    }
    buf[i] = static_cast<std::uint8_t>(x);
    return i + 1;
}

inline std::int64_t binary_put_varint(Slice<std::uint8_t> buf,
                                      std::int64_t x) {
    std::uint64_t ux = static_cast<std::uint64_t>(x) << 1;
    if (x < 0) {
        ux = ~ux;
    }
    return binary_put_uvarint(buf, ux);
}

inline std::tuple<std::uint64_t, std::int64_t> binary_uvarint(
    const Slice<std::uint8_t>& buf) {
    std::uint64_t x = 0;
    unsigned s = 0;
    std::int64_t i = 0;
    while (i < static_cast<std::int64_t>(buf.len)) {
        const std::uint8_t b = buf[i];
        if (i == 10) {
            return std::make_tuple(std::uint64_t(0), -(i + 1));
        }
        if (b < 0x80) {
            if (i == 9 && b > 1) {
                return std::make_tuple(std::uint64_t(0), -(i + 1));
            }
            return std::make_tuple(x | (static_cast<std::uint64_t>(b) << s),
                                   i + 1);
        }
        x |= static_cast<std::uint64_t>(b & 0x7f) << s;
        s += 7;
        i += 1;
    }
    return std::make_tuple(std::uint64_t(0), std::int64_t(0));
}

inline std::tuple<std::int64_t, std::int64_t> binary_varint(
    const Slice<std::uint8_t>& buf) {
    auto [ux, n] = binary_uvarint(buf);
    std::int64_t x = static_cast<std::int64_t>(ux >> 1);
    if ((ux & 1) != 0) {
        x = ~x;
    }
    return std::make_tuple(x, n);
}

inline Slice<std::uint8_t> binary_append_uvarint(
    const Slice<std::uint8_t>& buf, std::uint64_t x) {
    std::uint8_t tmp[10];
    std::int64_t n = 0;
    while (x >= 0x80) {
        tmp[n] = static_cast<std::uint8_t>(x | 0x80);
        x >>= 7;
        n += 1;
    }
    tmp[n] = static_cast<std::uint8_t>(x);
    n += 1;
    Slice<std::uint8_t> out = buf;
    std::int64_t i = 0;
    while (i < n) {
        out = append(out, tmp[i]);
        i += 1;
    }
    return out;
}

inline Slice<std::uint8_t> binary_append_varint(
    const Slice<std::uint8_t>& buf, std::int64_t x) {
    std::uint64_t ux = static_cast<std::uint64_t>(x) << 1;
    if (x < 0) {
        ux = ~ux;
    }
    return binary_append_uvarint(buf, ux);
}

} // namespace gocpp

#endif // GOCPP_STD_ENCODING_BINARY_BINARY_HPP
