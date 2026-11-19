#ifndef GOCPP_UNICODE_HPP
#define GOCPP_UNICODE_HPP

// unicode/utf8 and unicode/utf16 support for c++ emitted by the go to c++
// compiler.
//
// both packages are pure byte and rune transforms, so this header is a direct
// port of the reference implementations. the utf8 first-byte table and the
// accept ranges are copied from the go source so decoding accepts exactly the
// same byte sequences, including the shortest-form rule that rejects overlong
// encodings and the surrogate range.

#include <array>
#include <cstdint>
#include <string>
#include <tuple>
#include <vector>

namespace gocpp {

// numbers fundamental to the encoding, exported by unicode/utf8.
constexpr std::int32_t utf8_rune_error = 0xfffd;
constexpr std::int32_t utf8_rune_self = 0x80;
constexpr std::int32_t utf8_max_rune = 0x10ffff;
constexpr std::int64_t utf8_utf_max = 4;

namespace utf8detail {

constexpr std::uint8_t t1 = 0x00;
constexpr std::uint8_t tx = 0x80;
constexpr std::uint8_t t2 = 0xc0;
constexpr std::uint8_t t3 = 0xe0;
constexpr std::uint8_t t4 = 0xf0;
constexpr std::uint8_t t5 = 0xf8;

constexpr std::uint8_t maskx = 0x3f;
constexpr std::uint8_t mask2 = 0x1f;
constexpr std::uint8_t mask3 = 0x0f;
constexpr std::uint8_t mask4 = 0x07;

constexpr std::int32_t rune1_max = 1 << 7;
constexpr std::int32_t rune2_max = 1 << 11;
constexpr std::int32_t rune3_max = 1 << 16;

constexpr std::uint8_t locb = 0x80;
constexpr std::uint8_t hicb = 0xbf;

// the first nibble indexes accept_ranges or is f for the one byte cases.
constexpr std::uint8_t xx = 0xf1;
constexpr std::uint8_t as = 0xf0;
constexpr std::uint8_t s1 = 0x02;
constexpr std::uint8_t s2 = 0x13;
constexpr std::uint8_t s3 = 0x03;
constexpr std::uint8_t s4 = 0x23;
constexpr std::uint8_t s5 = 0x34;
constexpr std::uint8_t s6 = 0x04;
constexpr std::uint8_t s7 = 0x44;

constexpr std::int32_t surrogate_min = 0xd800;
constexpr std::int32_t surrogate_max = 0xdfff;

struct AcceptRange {
    std::uint8_t lo;
    std::uint8_t hi;
};

inline const std::array<std::uint8_t, 256>& first_table() {
    static const std::array<std::uint8_t, 256> table = [] {
        std::array<std::uint8_t, 256> t{};
        int i = 0;
        while (i < 0x80) {
            t[static_cast<std::size_t>(i)] = as;
            i += 1;
        }
        while (i < 0xc0) {
            t[static_cast<std::size_t>(i)] = xx;
            i += 1;
        }
        while (i < 0xc2) {
            t[static_cast<std::size_t>(i)] = xx;
            i += 1;
        }
        while (i < 0xe0) {
            t[static_cast<std::size_t>(i)] = s1;
            i += 1;
        }
        t[0xe0] = s2;
        t[0xe1] = s3;
        t[0xe2] = s3;
        t[0xe3] = s3;
        t[0xe4] = s3;
        t[0xe5] = s3;
        t[0xe6] = s3;
        t[0xe7] = s3;
        t[0xe8] = s3;
        t[0xe9] = s3;
        t[0xea] = s3;
        t[0xeb] = s3;
        t[0xec] = s3;
        t[0xed] = s4;
        t[0xee] = s3;
        t[0xef] = s3;
        t[0xf0] = s5;
        t[0xf1] = s6;
        t[0xf2] = s6;
        t[0xf3] = s6;
        t[0xf4] = s7;
        i = 0xf5;
        while (i < 0x100) {
            t[static_cast<std::size_t>(i)] = xx;
            i += 1;
        }
        return t;
    }();
    return table;
}

inline const std::array<AcceptRange, 16>& accept_ranges() {
    static const std::array<AcceptRange, 16> table = [] {
        std::array<AcceptRange, 16> t{};
        t[0] = AcceptRange{locb, hicb};
        t[1] = AcceptRange{0xa0, hicb};
        t[2] = AcceptRange{locb, 0x9f};
        t[3] = AcceptRange{0x90, hicb};
        t[4] = AcceptRange{locb, 0x8f};
        return t;
    }();
    return table;
}

inline bool valid_bytes(const std::uint8_t* p, std::size_t n) {
    std::size_t i = 0;
    while (i < n) {
        const std::uint8_t pi = p[i];
        if (pi < static_cast<std::uint8_t>(utf8_rune_self)) {
            i += 1;
            continue;
        }
        const std::uint8_t x = first_table()[pi];
        if (x == xx) {
            return false;
        }
        const std::size_t size = static_cast<std::size_t>(x & 7);
        if (i + size > n) {
            return false;
        }
        const AcceptRange accept = accept_ranges()[x >> 4];
        if (p[i + 1] < accept.lo || accept.hi < p[i + 1]) {
            return false;
        }
        if (size == 2) {
            // done
        } else if (p[i + 2] < locb || hicb < p[i + 2]) {
            return false;
        } else if (size == 3) {
            // done
        } else if (p[i + 3] < locb || hicb < p[i + 3]) {
            return false;
        }
        i += size;
    }
    return true;
}

inline bool rune_start(std::uint8_t b) {
    return (b & 0xc0) != 0x80;
}

// decode_at reads one rune from a raw byte pointer with the reference rules.
inline std::tuple<std::int32_t, std::int64_t> decode_at(
    const std::uint8_t* p, std::size_t n) {
    if (n < 1) {
        return std::make_tuple(utf8_rune_error, std::int64_t{0});
    }
    const std::uint8_t p0 = p[0];
    const std::uint8_t x = first_table()[p0];
    if (x >= as) {
        // as means ascii, xx means an invalid single byte; the reference
        // implementation derives the mask from the low bit of the table
        // entry, so as yields 0 and xx yields -1.
        const std::int32_t mask = (x & 1) != 0 ? -1 : 0;
        const std::int32_t value = (static_cast<std::int32_t>(p0) & ~mask)
            | (utf8_rune_error & mask);
        return std::make_tuple(value, std::int64_t{1});
    }
    const std::int64_t sz = static_cast<std::int64_t>(x & 7);
    const AcceptRange accept = accept_ranges()[x >> 4];
    if (static_cast<std::int64_t>(n) < sz) {
        return std::make_tuple(utf8_rune_error, std::int64_t{1});
    }
    const std::uint8_t b1 = p[1];
    if (b1 < accept.lo || accept.hi < b1) {
        return std::make_tuple(utf8_rune_error, std::int64_t{1});
    }
    if (sz <= 2) {
        return std::make_tuple(
            (static_cast<std::int32_t>(p0 & mask2) << 6)
                | static_cast<std::int32_t>(b1 & maskx),
            std::int64_t{2});
    }
    const std::uint8_t b2 = p[2];
    if (b2 < locb || hicb < b2) {
        return std::make_tuple(utf8_rune_error, std::int64_t{1});
    }
    if (sz <= 3) {
        return std::make_tuple(
            (static_cast<std::int32_t>(p0 & mask3) << 12)
                | (static_cast<std::int32_t>(b1 & maskx) << 6)
                | static_cast<std::int32_t>(b2 & maskx),
            std::int64_t{3});
    }
    const std::uint8_t b3 = p[3];
    if (b3 < locb || hicb < b3) {
        return std::make_tuple(utf8_rune_error, std::int64_t{1});
    }
    return std::make_tuple(
        (static_cast<std::int32_t>(p0 & mask4) << 18)
            | (static_cast<std::int32_t>(b1 & maskx) << 12)
            | (static_cast<std::int32_t>(b2 & maskx) << 6)
            | static_cast<std::int32_t>(b3 & maskx),
        std::int64_t{4});
}

inline bool full_at(const std::uint8_t* p, std::size_t n) {
    if (n == 0) {
        return false;
    }
    const std::uint8_t x = first_table()[p[0]];
    if (n >= static_cast<std::size_t>(x & 7)) {
        return true;
    }
    const AcceptRange accept = accept_ranges()[x >> 4];
    if (n > 1 && (p[1] < accept.lo || accept.hi < p[1])) {
        return true;
    }
    if (n > 2 && (p[2] < locb || hicb < p[2])) {
        return true;
    }
    return false;
}

inline std::int64_t rune_len(std::int32_t r) {
    if (r < 0) {
        return -1;
    }
    if (r <= rune1_max - 1) {
        return 1;
    }
    if (r <= rune2_max - 1) {
        return 2;
    }
    if (surrogate_min <= r && r <= surrogate_max) {
        return -1;
    }
    if (r <= rune3_max - 1) {
        return 3;
    }
    if (r <= utf8_max_rune) {
        return 4;
    }
    return -1;
}

// encode writes the encoding of r into p, which must have room for four
// bytes. it returns the number of bytes written.
inline std::int64_t encode_at(std::uint8_t* p, std::int32_t r) {
    const std::uint32_t u = static_cast<std::uint32_t>(r);
    if (u <= static_cast<std::uint32_t>(rune1_max - 1)) {
        p[0] = static_cast<std::uint8_t>(r);
        return 1;
    }
    if (u <= static_cast<std::uint32_t>(rune2_max - 1)) {
        p[0] = static_cast<std::uint8_t>(t2 | (u >> 6));
        p[1] = static_cast<std::uint8_t>(tx | (u & maskx));
        return 2;
    }
    if (u < static_cast<std::uint32_t>(surrogate_min)
        || (u > static_cast<std::uint32_t>(surrogate_max)
            && u <= static_cast<std::uint32_t>(rune3_max - 1))) {
        p[0] = static_cast<std::uint8_t>(t3 | (u >> 12));
        p[1] = static_cast<std::uint8_t>(tx | ((u >> 6) & maskx));
        p[2] = static_cast<std::uint8_t>(tx | (u & maskx));
        return 3;
    }
    if (u > static_cast<std::uint32_t>(rune3_max - 1)
        && u <= static_cast<std::uint32_t>(utf8_max_rune)) {
        p[0] = static_cast<std::uint8_t>(t4 | (u >> 18));
        p[1] = static_cast<std::uint8_t>(tx | ((u >> 12) & maskx));
        p[2] = static_cast<std::uint8_t>(tx | ((u >> 6) & maskx));
        p[3] = static_cast<std::uint8_t>(tx | (u & maskx));
        return 4;
    }
    p[0] = static_cast<std::uint8_t>(t3 | (utf8_rune_error >> 12));
    p[1] = static_cast<std::uint8_t>(tx
        | ((utf8_rune_error >> 6) & maskx));
    p[2] = static_cast<std::uint8_t>(tx | (utf8_rune_error & maskx));
    return 3;
}

} // namespace utf8detail

// ---------------------------------------------------------------- unicode/utf8

inline bool utf8_full_rune(Slice<std::uint8_t> p) {
    const std::uint8_t* base = p.buf == nullptr ? nullptr : p.buf->data() + p.off;
    return utf8detail::full_at(base, p.len);
}

inline bool utf8_full_rune_in_string(const std::string& s) {
    return utf8detail::full_at(
        reinterpret_cast<const std::uint8_t*>(s.data()), s.size());
}

inline std::tuple<std::int32_t, std::int64_t> utf8_decode_rune(
    Slice<std::uint8_t> p) {
    const std::uint8_t* base = p.buf == nullptr ? nullptr : p.buf->data() + p.off;
    return utf8detail::decode_at(base, p.len);
}

inline std::tuple<std::int32_t, std::int64_t> utf8_decode_rune_in_string(
    const std::string& s) {
    return utf8detail::decode_at(
        reinterpret_cast<const std::uint8_t*>(s.data()), s.size());
}

inline std::tuple<std::int32_t, std::int64_t> utf8_decode_last_rune(
    Slice<std::uint8_t> p) {
    if (p.len == 0) {
        return std::make_tuple(utf8_rune_error, std::int64_t{0});
    }
    const std::uint8_t* base = p.buf->data() + p.off;
    std::int64_t end = static_cast<std::int64_t>(p.len);
    std::int64_t start = end - 1;
    std::int32_t r = static_cast<std::int32_t>(base[start]);
    if (r < utf8_rune_self) {
        return std::make_tuple(r, std::int64_t{1});
    }
    std::int64_t lim = end - utf8_utf_max;
    if (lim < 0) {
        lim = 0;
    }
    start -= 1;
    while (start >= lim) {
        if (utf8detail::rune_start(base[start])) {
            break;
        }
        start -= 1;
    }
    if (start < 0) {
        start = 0;
    }
    const std::tuple<std::int32_t, std::int64_t> got =
        utf8detail::decode_at(base + start,
            static_cast<std::size_t>(end - start));
    const std::int64_t size = std::get<1>(got);
    if (start + size != end) {
        return std::make_tuple(utf8_rune_error, std::int64_t{1});
    }
    return got;
}

inline std::tuple<std::int32_t, std::int64_t> utf8_decode_last_rune_in_string(
    const std::string& s) {
    if (s.empty()) {
        return std::make_tuple(utf8_rune_error, std::int64_t{0});
    }
    const std::uint8_t* base =
        reinterpret_cast<const std::uint8_t*>(s.data());
    std::int64_t end = static_cast<std::int64_t>(s.size());
    std::int64_t start = end - 1;
    std::int32_t r = static_cast<std::int32_t>(base[start]);
    if (r < utf8_rune_self) {
        return std::make_tuple(r, std::int64_t{1});
    }
    std::int64_t lim = end - utf8_utf_max;
    if (lim < 0) {
        lim = 0;
    }
    start -= 1;
    while (start >= lim) {
        if (utf8detail::rune_start(base[start])) {
            break;
        }
        start -= 1;
    }
    if (start < 0) {
        start = 0;
    }
    const std::tuple<std::int32_t, std::int64_t> got =
        utf8detail::decode_at(base + start,
            static_cast<std::size_t>(end - start));
    const std::int64_t size = std::get<1>(got);
    if (start + size != end) {
        return std::make_tuple(utf8_rune_error, std::int64_t{1});
    }
    return got;
}

inline std::int64_t utf8_rune_len(std::int32_t r) {
    return utf8detail::rune_len(r);
}

inline std::int64_t utf8_encode_rune(Slice<std::uint8_t> p, std::int32_t r) {
    if (p.buf == nullptr || p.len < 4) {
        // go documents that p must be large enough; panic like a bounds check.
        panic(std::string("runtime error: slice bounds out of range"));
    }
    return utf8detail::encode_at(p.buf->data() + p.off, r);
}

inline Slice<std::uint8_t> utf8_append_rune(Slice<std::uint8_t> p,
                                            std::int32_t r) {
    std::uint8_t buf[4];
    const std::int64_t n = utf8detail::encode_at(buf, r);
    Slice<std::uint8_t> out = p;
    slice_grow(out, static_cast<std::size_t>(n));
    std::uint8_t* dst = out.buf->data() + out.off + out.len;
    std::size_t i = 0;
    while (i < static_cast<std::size_t>(n)) {
        dst[i] = buf[i];
        i += 1;
    }
    out.len += static_cast<std::size_t>(n);
    return out;
}

inline std::int64_t utf8_rune_count(Slice<std::uint8_t> p) {
    const std::uint8_t* base = p.buf == nullptr ? nullptr : p.buf->data() + p.off;
    std::size_t i = 0;
    std::int64_t total = 0;
    while (i < p.len) {
        const std::int64_t width = std::get<1>(
            utf8detail::decode_at(base + i, p.len - i));
        i += width == 0 ? 1 : static_cast<std::size_t>(width);
        total += 1;
    }
    return total;
}

inline std::int64_t utf8_rune_count_in_string(const std::string& s) {
    const std::uint8_t* base =
        reinterpret_cast<const std::uint8_t*>(s.data());
    std::size_t i = 0;
    std::int64_t total = 0;
    while (i < s.size()) {
        const std::int64_t width = std::get<1>(
            utf8detail::decode_at(base + i, s.size() - i));
        i += width == 0 ? 1 : static_cast<std::size_t>(width);
        total += 1;
    }
    return total;
}

inline bool utf8_rune_start(std::uint8_t b) {
    return utf8detail::rune_start(b);
}

inline bool utf8_valid(Slice<std::uint8_t> p) {
    const std::uint8_t* base = p.buf == nullptr ? nullptr : p.buf->data() + p.off;
    return utf8detail::valid_bytes(base, p.len);
}

inline bool utf8_valid_string(const std::string& s) {
    return utf8detail::valid_bytes(
        reinterpret_cast<const std::uint8_t*>(s.data()), s.size());
}

inline bool utf8_valid_rune(std::int32_t r) {
    return r >= 0 && r <= utf8_max_rune
        && (r < 0xd800 || r > 0xdfff);
}

// --------------------------------------------------------------- unicode/utf16

namespace utf16detail {

constexpr std::int32_t replacement_char = 0xfffd;
constexpr std::int32_t max_rune = 0x10ffff;
constexpr std::int32_t surr1 = 0xd800;
constexpr std::int32_t surr2 = 0xdc00;
constexpr std::int32_t surr3 = 0xe000;
constexpr std::int32_t surr_self = 0x10000;

} // namespace utf16detail

inline bool utf16_is_surrogate(std::int32_t r) {
    return utf16detail::surr1 <= r && r < utf16detail::surr3;
}

inline std::int32_t utf16_decode_rune(std::int32_t r1, std::int32_t r2) {
    if (utf16detail::surr1 <= r1 && r1 < utf16detail::surr2
        && utf16detail::surr2 <= r2 && r2 < utf16detail::surr3) {
        return (((r1 - utf16detail::surr1) << 10)
                | (r2 - utf16detail::surr2)) + utf16detail::surr_self;
    }
    return utf16detail::replacement_char;
}

inline std::tuple<std::int32_t, std::int32_t> utf16_encode_rune(
    std::int32_t r) {
    if (r < utf16detail::surr_self || r > utf16detail::max_rune) {
        return std::make_tuple(utf16detail::replacement_char,
            utf16detail::replacement_char);
    }
    const std::int32_t v = r - utf16detail::surr_self;
    return std::make_tuple(utf16detail::surr1 + ((v >> 10) & 0x3ff),
        utf16detail::surr2 + (v & 0x3ff));
}

inline std::int64_t utf16_rune_len(std::int32_t r) {
    if ((0 <= r && r < utf16detail::surr1)
        || (utf16detail::surr3 <= r && r < utf16detail::surr_self)) {
        return 1;
    }
    if (utf16detail::surr_self <= r && r <= utf16detail::max_rune) {
        return 2;
    }
    return -1;
}

inline Slice<std::uint16_t> utf16_encode(Slice<std::int32_t> s) {
    std::int64_t n = static_cast<std::int64_t>(s.len);
    std::size_t i = 0;
    while (i < s.len) {
        if (s[i] >= utf16detail::surr_self) {
            n += 1;
        }
        i += 1;
    }
    Slice<std::uint16_t> a = make_slice<std::uint16_t>(
        static_cast<std::size_t>(n));
    std::int64_t used = 0;
    i = 0;
    while (i < s.len) {
        const std::int32_t v = s[i];
        const std::int64_t need = utf16_rune_len(v);
        if (need == 1) {
            (*a.buf)[static_cast<std::size_t>(a.off + used)] =
                static_cast<std::uint16_t>(v);
            used += 1;
        } else if (need == 2) {
            const std::tuple<std::int32_t, std::int32_t> pair =
                utf16_encode_rune(v);
            (*a.buf)[static_cast<std::size_t>(a.off + used)] =
                static_cast<std::uint16_t>(std::get<0>(pair));
            (*a.buf)[static_cast<std::size_t>(a.off + used + 1)] =
                static_cast<std::uint16_t>(std::get<1>(pair));
            used += 2;
        } else {
            (*a.buf)[static_cast<std::size_t>(a.off + used)] =
                static_cast<std::uint16_t>(utf16detail::replacement_char);
            used += 1;
        }
        i += 1;
    }
    a.len = static_cast<std::size_t>(used);
    return a;
}

inline Slice<std::uint16_t> utf16_append_rune(Slice<std::uint16_t> a,
                                              std::int32_t r) {
    if ((0 <= r && r < utf16detail::surr1)
        || (utf16detail::surr3 <= r && r < utf16detail::surr_self)) {
        Slice<std::uint16_t> out = a;
        slice_grow(out, 1);
        (*out.buf)[static_cast<std::size_t>(out.off + out.len)] =
            static_cast<std::uint16_t>(r);
        out.len += 1;
        return out;
    }
    if (utf16detail::surr_self <= r && r <= utf16detail::max_rune) {
        const std::tuple<std::int32_t, std::int32_t> pair =
            utf16_encode_rune(r);
        Slice<std::uint16_t> out = a;
        slice_grow(out, 2);
        (*out.buf)[static_cast<std::size_t>(out.off + out.len)] =
            static_cast<std::uint16_t>(std::get<0>(pair));
        (*out.buf)[static_cast<std::size_t>(out.off + out.len + 1)] =
            static_cast<std::uint16_t>(std::get<1>(pair));
        out.len += 2;
        return out;
    }
    Slice<std::uint16_t> out = a;
    slice_grow(out, 1);
    (*out.buf)[static_cast<std::size_t>(out.off + out.len)] =
        static_cast<std::uint16_t>(utf16detail::replacement_char);
    out.len += 1;
    return out;
}

inline Slice<std::int32_t> utf16_decode(Slice<std::uint16_t> s) {
    std::vector<std::int32_t> runes;
    runes.reserve(s.len);
    std::size_t i = 0;
    while (i < s.len) {
        const std::int32_t r = static_cast<std::int32_t>(s[i]);
        std::int32_t ar = 0;
        if (r < utf16detail::surr1 || utf16detail::surr3 <= r) {
            ar = r;
        } else if (utf16detail::surr1 <= r && r < utf16detail::surr2
            && i + 1 < s.len
            && utf16detail::surr2 <= static_cast<std::int32_t>(s[i + 1])
            && static_cast<std::int32_t>(s[i + 1]) < utf16detail::surr3) {
            ar = utf16_decode_rune(r,
                static_cast<std::int32_t>(s[i + 1]));
            i += 1;
        } else {
            ar = utf16detail::replacement_char;
        }
        runes.push_back(ar);
        i += 1;
    }
    Slice<std::int32_t> out = make_slice<std::int32_t>(runes.size());
    std::size_t j = 0;
    while (j < runes.size()) {
        (*out.buf)[out.off + j] = runes[j];
        j += 1;
    }
    return out;
}

} // namespace gocpp

#endif // GOCPP_UNICODE_HPP
