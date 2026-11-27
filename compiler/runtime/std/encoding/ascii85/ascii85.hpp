#ifndef GOCPP_STD_ENCODING_ASCII85_ASCII85_HPP
#define GOCPP_STD_ENCODING_ASCII85_ASCII85_HPP

// encoding/ascii85 for c++ emitted by the go to c++ compiler.
//
// ascii85 has no configuration: Encode packs 4 byte groups into 5 base 85
// digits (with the all-zero shortcut 'z'), and Decode reverses that, ignoring
// space and control characters. the streaming NewEncoder and NewDecoder are
// not modelled because the subset has no io.Writer/io.Reader interface; the
// one-shot helpers below cover the package API that the compiler accepts.


#include <cstdint>
#include <string>
#include <tuple>
#include <vector>

namespace gocpp {

inline Error ascii85_corrupt(std::int64_t pos) {
    return new_error("illegal ascii85 data at input byte "
                     + std::to_string(pos));
}

// ascii85_max_encoded_len is MaxEncodedLen: five output bytes per four input
// bytes, rounding up.
inline std::int64_t ascii85_max_encoded_len(std::int64_t n) {
    return (n + 3) / 4 * 5;
}

// ascii85_encode writes at most MaxEncodedLen(src.len) bytes to dst and
// returns the number actually written. a short destination is a caller bug in
// go as well, so it panics with the index error.
inline std::int64_t ascii85_encode(Slice<std::uint8_t> dst,
                                   Slice<std::uint8_t> src) {
    if (src.len == 0) {
        return 0;
    }
    std::uint8_t* d = dst.buf == nullptr ? nullptr : dst.buf->data() + dst.off;
    const std::uint8_t* s = src.buf == nullptr
        ? nullptr : src.buf->data() + src.off;
    std::int64_t slen = static_cast<std::int64_t>(src.len);
    std::int64_t di = 0;
    std::int64_t n = 0;
    while (slen > 0) {
        // go touches five destination bytes at the start of every block, even
        // when the block shortens to a single 'z', so a short destination
        // panics here rather than at the end.
        if (di + 5 > static_cast<std::int64_t>(dst.len)) {
            panic(std::string("index out of range"));
        }
        d[di + 0] = 0;
        d[di + 1] = 0;
        d[di + 2] = 0;
        d[di + 3] = 0;
        d[di + 4] = 0;
        std::uint32_t v = 0;
        if (slen >= 4) {
            v |= static_cast<std::uint32_t>(s[3]);
        }
        if (slen >= 3) {
            v |= static_cast<std::uint32_t>(s[2]) << 8;
        }
        if (slen >= 2) {
            v |= static_cast<std::uint32_t>(s[1]) << 16;
        }
        v |= static_cast<std::uint32_t>(s[0]) << 24;
        if (v == 0 && slen >= 4) {
            d[di] = 'z';
            di += 1;
            s += 4;
            slen -= 4;
            n += 1;
            continue;
        }
        std::int64_t i = 4;
        while (i >= 0) {
            d[di + static_cast<std::size_t>(i)] =
                static_cast<std::uint8_t>('!' + static_cast<std::uint8_t>(v % 85));
            v /= 85;
            i -= 1;
        }
        std::int64_t m = 5;
        if (slen < 4) {
            m -= 4 - slen;
            slen = 0;
        } else {
            s += 4;
            slen -= 4;
        }
        di += m;
        n += m;
    }
    return n;
}

// ascii85_decode decodes src into dst. it returns the bytes written, the
// source bytes consumed, and the first corrupt position. as in go, an invalid
// byte discards both counters and reports only the position, and a destination
// with fewer than four bytes left simply stops without an error.
inline std::tuple<std::int64_t, std::int64_t, Error> ascii85_decode(
    Slice<std::uint8_t> dst, Slice<std::uint8_t> src, bool flush) {
    std::uint8_t* d = dst.buf == nullptr ? nullptr : dst.buf->data() + dst.off;
    const std::uint8_t* s = src.buf == nullptr
        ? nullptr : src.buf->data() + src.off;
    const std::int64_t dlen = static_cast<std::int64_t>(dst.len);
    const std::int64_t slen = static_cast<std::int64_t>(src.len);
    std::uint32_t v = 0;
    std::int64_t nb = 0;
    std::int64_t ndst = 0;
    std::int64_t nsrc = 0;
    std::int64_t i = 0;
    while (i < slen) {
        if (dlen - ndst < 4) {
            return std::make_tuple(ndst, nsrc, Error{});
        }
        const std::uint8_t b = s[i];
        if (b <= ' ') {
            i += 1;
            continue;
        }
        if (b == 'z' && nb == 0) {
            nb = 5;
            v = 0;
        } else if (b >= '!' && b <= 'u') {
            v = v * 85 + static_cast<std::uint32_t>(b - '!');
            nb += 1;
        } else {
            return std::make_tuple(std::int64_t{0}, std::int64_t{0},
                ascii85_corrupt(i));
        }
        if (nb == 5) {
            nsrc = i + 1;
            d[ndst] = static_cast<std::uint8_t>(v >> 24);
            d[ndst + 1] = static_cast<std::uint8_t>(v >> 16);
            d[ndst + 2] = static_cast<std::uint8_t>(v >> 8);
            d[ndst + 3] = static_cast<std::uint8_t>(v);
            ndst += 4;
            nb = 0;
            v = 0;
        }
        i += 1;
    }
    if (flush) {
        nsrc = slen;
        if (nb > 0) {
            if (nb == 1) {
                return std::make_tuple(std::int64_t{0}, std::int64_t{0},
                    ascii85_corrupt(slen));
            }
            std::int64_t k = nb;
            while (k < 5) {
                v = v * 85 + 84;
                k += 1;
            }
            std::int64_t avail = dlen - ndst;
            if (avail < 0) {
                avail = 0;
            }
            std::int64_t outn = nb - 1;
            if (outn > avail) {
                outn = avail;
            }
            k = 0;
            while (k < outn) {
                d[ndst] = static_cast<std::uint8_t>(v >> 24);
                v <<= 8;
                ndst += 1;
                k += 1;
            }
        }
    }
    return std::make_tuple(ndst, nsrc, Error{});
}

inline std::string ascii85_encode_to_string(Slice<std::uint8_t> src) {
    const std::size_t n = static_cast<std::size_t>(
        ascii85_max_encoded_len(static_cast<std::int64_t>(src.len)));
    auto buf = std::make_shared<std::vector<std::uint8_t>>(n, 0);
    Slice<std::uint8_t> dst(buf, 0, n, n);
    const std::int64_t wrote = ascii85_encode(dst, src);
    std::string out;
    out.reserve(static_cast<std::size_t>(wrote));
    std::int64_t i = 0;
    while (i < wrote) {
        out.push_back(static_cast<char>((*buf)[static_cast<std::size_t>(i)]));
        i += 1;
    }
    return out;
}

} // namespace gocpp

#endif // GOCPP_STD_ENCODING_ASCII85_ASCII85_HPP
