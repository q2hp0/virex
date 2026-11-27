#ifndef GOCPP_UNICODE_HPP
#define GOCPP_UNICODE_HPP

#include "std/unicode/utf8/utf8.hpp"

namespace gocpp {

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
