#ifndef GOCPP_STD_ENCODING_HEX_HEX_HPP
#define GOCPP_STD_ENCODING_HEX_HEX_HPP

// encoding/hex support for c++ emitted by the go to c++ compiler.

#include <cstddef>
#include <cstdint>
#include <string>
#include <tuple>
#include <vector>

namespace gocpp {

// encoding/hex. DecodeString mirrors go's diagnostics for an odd length and
// for the first non hexadecimal byte.
inline std::string hex_encode(const Slice<std::uint8_t>& data) {
    static const char* digits = "0123456789abcdef";
    std::string out;
    out.reserve(data.len * 2);
    std::size_t i = 0;
    while (i < data.len) {
        const std::uint8_t b = data[i];
        out.push_back(digits[b >> 4]);
        out.push_back(digits[b & 0x0f]);
        i += 1;
    }
    return out;
}

inline std::tuple<Slice<std::uint8_t>, Error> hex_decode(
    const std::string& s) {
    const auto bad_byte = [](char c) {
        const int code = static_cast<unsigned char>(c);
        return new_error("encoding/hex: invalid byte: U+"
            + sprintf("%04X", code) + " " + quote_rune(code));
    };
    const auto nibble = [](char c) -> int {
        if (c >= '0' && c <= '9') {
            return c - '0';
        }
        if (c >= 'a' && c <= 'f') {
            return c - 'a' + 10;
        }
        if (c >= 'A' && c <= 'F') {
            return c - 'A' + 10;
        }
        return -1;
    };
    std::vector<std::uint8_t> out;
    out.reserve(s.size() / 2);
    std::size_t i = 0;
    while (i + 1 < s.size()) {
        const int hi = nibble(s[i]);
        if (hi < 0) {
            return std::make_tuple(bytes_from_vector(std::move(out)),
                                   bad_byte(s[i]));
        }
        const int lo = nibble(s[i + 1]);
        if (lo < 0) {
            return std::make_tuple(bytes_from_vector(std::move(out)),
                                   bad_byte(s[i + 1]));
        }
        out.push_back(static_cast<std::uint8_t>((hi << 4) | lo));
        i += 2;
    }
    // go checks the lone trailing byte for validity before reporting the
    // length, and keeps the bytes decoded so far.
    if (s.size() % 2 == 1) {
        if (nibble(s[s.size() - 1]) < 0) {
            return std::make_tuple(bytes_from_vector(std::move(out)),
                                   bad_byte(s[s.size() - 1]));
        }
        return std::make_tuple(bytes_from_vector(std::move(out)),
            new_error("encoding/hex: odd length hex string"));
    }
    return std::make_tuple(bytes_from_vector(std::move(out)), Error{});
}

// Encode writes the lowercase hex form into dst and returns the byte count.
// go slices dst to the encoded length, so a short buffer panics through the
// same bounds check emitted indexing uses.
inline std::int64_t hex_encode_into(Slice<std::uint8_t> dst,
                                    const Slice<std::uint8_t>& src) {
    static const char* digits = "0123456789abcdef";
    const std::size_t need = src.len * 2;
    if (dst.len < need) {
        panic("runtime error: slice bounds out of range");
    }
    std::size_t i = 0;
    while (i < src.len) {
        const std::uint8_t b = src[i];
        dst[i * 2] = static_cast<std::uint8_t>(digits[b >> 4]);
        dst[i * 2 + 1] = static_cast<std::uint8_t>(digits[b & 0x0f]);
        i += 1;
    }
    return static_cast<std::int64_t>(need);
}

// Decode writes decoded bytes into dst. like go it does not bounds check dst
// first; the write itself panics when the buffer is too small.
inline std::tuple<std::int64_t, Error> hex_decode_into(
    Slice<std::uint8_t> dst, const Slice<std::uint8_t>& src) {
    const auto bad_byte = [](std::uint8_t c) {
        return new_error("encoding/hex: invalid byte: U+"
            + sprintf("%04X", static_cast<int>(c)) + " " + quote_rune(c));
    };
    const auto nibble = [](std::uint8_t c) -> int {
        if (c >= '0' && c <= '9') {
            return c - '0';
        }
        if (c >= 'a' && c <= 'f') {
            return c - 'a' + 10;
        }
        if (c >= 'A' && c <= 'F') {
            return c - 'A' + 10;
        }
        return -1;
    };
    std::size_t i = 0;
    while (i + 1 < src.len) {
        const int hi = nibble(src[i]);
        if (hi < 0) {
            return std::make_tuple(static_cast<std::int64_t>(i / 2),
                                   bad_byte(src[i]));
        }
        const int lo = nibble(src[i + 1]);
        if (lo < 0) {
            return std::make_tuple(static_cast<std::int64_t>(i / 2),
                                   bad_byte(src[i + 1]));
        }
        dst[i / 2] = static_cast<std::uint8_t>((hi << 4) | lo);
        i += 2;
    }
    if (src.len % 2 == 1) {
        if (nibble(src[src.len - 1]) < 0) {
            return std::make_tuple(static_cast<std::int64_t>(i / 2),
                                   bad_byte(src[src.len - 1]));
        }
        return std::make_tuple(static_cast<std::int64_t>(i / 2),
            new_error("encoding/hex: odd length hex string"));
    }
    return std::make_tuple(static_cast<std::int64_t>(src.len / 2), Error{});
}

// Dump formats data exactly like go's hex.Dump: eight hex offset digits, two
// spaces, sixteen byte columns with a gap after the eighth, the printable
// rendering, and a trailing newline per line.
inline std::string hex_dump(const Slice<std::uint8_t>& data) {
    static const char* digits = "0123456789abcdef";
    std::string out;
    std::size_t i = 0;
    while (i < data.len) {
        const std::size_t n = data.len - i < 16 ? data.len - i : 16;
        // the offset is eight lowercase hex digits, zero padded.
        std::size_t off = i;
        std::uint8_t digits8[8];
        int d = 7;
        while (d >= 0) {
            digits8[d] = static_cast<std::uint8_t>(off & 0x0f);
            off >>= 4;
            d -= 1;
        }
        d = 0;
        while (d < 8) {
            out.push_back(digits[digits8[d]]);
            d += 1;
        }
        out += "  ";
        std::size_t j = 0;
        while (j < n) {
            if (j == 8) {
                out.push_back(' ');
            }
            const std::uint8_t b = data[i + j];
            out.push_back(digits[b >> 4]);
            out.push_back(digits[b & 0x0f]);
            out.push_back(' ');
            j += 1;
        }
        if (n < 16) {
            std::size_t pad = (16 - n) * 3;
            while (pad > 0) {
                out.push_back(' ');
                pad -= 1;
            }
            if (n < 8) {
                out.push_back(' ');
            }
        }
        out += " |";
        j = 0;
        while (j < n) {
            const std::uint8_t b = data[i + j];
            out.push_back((b >= 0x20 && b <= 0x7e)
                ? static_cast<char>(b) : '.');
            j += 1;
        }
        out += "|\n";
        i += 16;
    }
    return out;
}

inline Slice<std::uint8_t> hex_append_encode(Slice<std::uint8_t> dst,
                                              const Slice<std::uint8_t>& src) {
    const std::size_t old_len = dst.len;
    const std::size_t add = src.len * 2;
    auto buf = std::make_shared<std::vector<std::uint8_t>>(old_len + add, 0);
    for (std::size_t i = 0; i < old_len; ++i) {
        (*buf)[i] = dst[i];
    }
    Slice<std::uint8_t> full(buf, 0, old_len + add, old_len + add);
    if (add > 0) {
        Slice<std::uint8_t> tail(buf, old_len, add, add);
        hex_encode_into(tail, src);
    }
    return full;
}

inline std::tuple<Slice<std::uint8_t>, Error> hex_append_decode(
    Slice<std::uint8_t> dst, const Slice<std::uint8_t>& src) {
    const std::size_t old_len = dst.len;
    const std::size_t add = src.len / 2;
    auto buf = std::make_shared<std::vector<std::uint8_t>>(old_len + add, 0);
    for (std::size_t i = 0; i < old_len; ++i) {
        (*buf)[i] = dst[i];
    }
    Slice<std::uint8_t> tail(buf, old_len, add, add);
    const auto dec = hex_decode_into(tail, src);
    const std::size_t n = static_cast<std::size_t>(std::get<0>(dec));
    return std::make_tuple(Slice<std::uint8_t>(buf, 0, old_len + n, old_len + add),
                           std::get<1>(dec));
}

} // namespace gocpp

#endif // GOCPP_STD_ENCODING_HEX_HEX_HPP
