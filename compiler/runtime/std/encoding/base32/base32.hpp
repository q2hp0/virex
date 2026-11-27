#ifndef GOCPP_STD_ENCODING_BASE32_BASE32_HPP
#define GOCPP_STD_ENCODING_BASE32_BASE32_HPP

// encoding/base32 for c++ emitted by the go to c++ compiler.
//
// an Encoding is a small value record holding the 32 byte alphabet, the 256
// entry decode map, and the padding character. StdEncoding and HexEncoding are
// immutable singletons, and WithPadding returns a pointer to a copy, exactly
// like go.
//
// decoding follows go's quantum decoder step for step, including the byte
// position in the "illegal base32 data at input byte N" message, the
// tolerance of \r and \n anywhere in the input, the five legal padding
// lengths, and the rejection of the 1, 3, and 6 symbol partial quanta.


#include <array>
#include <cstdint>
#include <string>
#include <tuple>
#include <vector>

namespace gocpp {

// go spells NoPadding as -1 so a byte comparison against the padding
// character can never match it.
constexpr std::int32_t base32_std_padding = '=';
constexpr std::int32_t base32_no_padding = -1;

struct Base32Encoding {
    std::array<std::uint8_t, 32> encode{};
    std::array<std::uint8_t, 256> decode{};
    std::int32_t pad = base32_std_padding;
};

inline Error base32_corrupt(std::int64_t pos) {
    return new_error("illegal base32 data at input byte "
                     + std::to_string(pos));
}

// the invalid entry of the decode map. every byte that is not in the
// alphabet keeps this value, so a single comparison classifies it.
constexpr std::uint8_t base32_invalid = 0xffu;

inline Base32Encoding base32_build(const std::string& alphabet) {
    if (alphabet.size() != 32) {
        panic(std::string("encoding alphabet is not 32-bytes long"));
    }
    Base32Encoding e;
    e.decode.fill(base32_invalid);
    std::size_t i = 0;
    while (i < 32) {
        e.encode[i] = static_cast<std::uint8_t>(alphabet[i]);
        i += 1;
    }
    i = 0;
    while (i < alphabet.size()) {
        const std::uint8_t c = static_cast<std::uint8_t>(alphabet[i]);
        if (c == '\n' || c == '\r') {
            panic(std::string("encoding alphabet contains newline "
                              "character"));
        }
        if (e.decode[c] != base32_invalid) {
            panic(std::string("encoding alphabet includes duplicate "
                              "symbols"));
        }
        e.decode[c] = static_cast<std::uint8_t>(i);
        i += 1;
    }
    return e;
}

inline Base32Encoding* base32_new_encoding(const std::string& alphabet) {
    return new Base32Encoding(base32_build(alphabet));
}

inline const Base32Encoding* base32_require(const Base32Encoding* e) {
    if (e == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
    return e;
}

inline Base32Encoding* base32_with_padding(Base32Encoding enc,
                                           std::int32_t padding) {
    if (padding < base32_no_padding || padding == '\r' || padding == '\n'
        || padding > 0xff) {
        panic(std::string("invalid padding"));
    }
    if (padding != base32_no_padding
        && enc.decode[static_cast<std::uint8_t>(padding)] != base32_invalid) {
        panic(std::string("padding contained in alphabet"));
    }
    enc.pad = padding;
    return new Base32Encoding(enc);
}

inline Base32Encoding* base32_with_padding(Base32Encoding* enc,
                                           std::int32_t padding) {
    return base32_with_padding(*base32_require(enc), padding);
}

inline Base32Encoding* base32_std_encoding() {
    static Base32Encoding* e =
        base32_new_encoding("ABCDEFGHIJKLMNOPQRSTUVWXYZ234567");
    return e;
}

inline Base32Encoding* base32_hex_encoding() {
    static Base32Encoding* e =
        base32_new_encoding("0123456789ABCDEFGHIJKLMNOPQRSTUV");
    return e;
}

inline std::int64_t base32_encoded_len(const Base32Encoding& e,
                                       std::int64_t n) {
    if (e.pad == base32_no_padding) {
        return n / 5 * 8 + (n % 5 * 8 + 4) / 5;
    }
    return (n + 4) / 5 * 8;
}

inline std::int64_t base32_decoded_len(const Base32Encoding& e,
                                       std::int64_t n) {
    if (e.pad == base32_no_padding) {
        return n * 5 / 8;
    }
    return n / 8 * 5;
}

inline std::int64_t base32_encoded_len(const Base32Encoding* e,
                                       std::int64_t n) {
    return base32_encoded_len(*base32_require(e), n);
}

inline std::int64_t base32_decoded_len(const Base32Encoding* e,
                                       std::int64_t n) {
    return base32_decoded_len(*base32_require(e), n);
}

// base32_encode writes EncodedLen(src.len) bytes to dst and returns nothing,
// mirroring go's Encode. the five byte quantum is the hot path; the trailing
// partial quantum fills its symbols from the top down and then pads.
inline void base32_encode(const Base32Encoding& e, Slice<std::uint8_t> dst,
                          Slice<std::uint8_t> src) {
    if (src.len == 0) {
        return;
    }
    // go indexes dst directly, so a short destination panics with the same
    // index error.
    if (static_cast<std::int64_t>(dst.len) < base32_encoded_len(
        e, static_cast<std::int64_t>(src.len))) {
        panic(std::string("index out of range"));
    }
    std::uint8_t* d = dst.buf == nullptr ? nullptr : dst.buf->data() + dst.off;
    const std::uint8_t* s = src.buf == nullptr
        ? nullptr : src.buf->data() + src.off;
    const std::int64_t srclen = static_cast<std::int64_t>(src.len);
    std::int64_t si = 0;
    std::int64_t di = 0;
    const std::int64_t n = (srclen / 5) * 5;
    while (si < n) {
        const std::uint32_t hi = (static_cast<std::uint32_t>(s[si + 0]) << 24)
            | (static_cast<std::uint32_t>(s[si + 1]) << 16)
            | (static_cast<std::uint32_t>(s[si + 2]) << 8)
            | static_cast<std::uint32_t>(s[si + 3]);
        const std::uint32_t lo = (hi << 8) | static_cast<std::uint32_t>(s[si + 4]);
        d[di + 0] = e.encode[(hi >> 27) & 0x1f];
        d[di + 1] = e.encode[(hi >> 22) & 0x1f];
        d[di + 2] = e.encode[(hi >> 17) & 0x1f];
        d[di + 3] = e.encode[(hi >> 12) & 0x1f];
        d[di + 4] = e.encode[(hi >> 7) & 0x1f];
        d[di + 5] = e.encode[(hi >> 2) & 0x1f];
        d[di + 6] = e.encode[(lo >> 5) & 0x1f];
        d[di + 7] = e.encode[lo & 0x1f];
        si += 5;
        di += 8;
    }
    const std::int64_t remain = srclen - si;
    if (remain == 0) {
        return;
    }
    std::uint32_t val = 0;
    if (remain == 4) {
        val |= static_cast<std::uint32_t>(s[si + 3]);
        d[di + 6] = e.encode[(val << 3) & 0x1f];
        d[di + 5] = e.encode[(val >> 2) & 0x1f];
    }
    if (remain >= 3) {
        val |= static_cast<std::uint32_t>(s[si + 2]) << 8;
        d[di + 4] = e.encode[(val >> 7) & 0x1f];
    }
    if (remain >= 2) {
        val |= static_cast<std::uint32_t>(s[si + 1]) << 16;
        d[di + 3] = e.encode[(val >> 12) & 0x1f];
        d[di + 2] = e.encode[(val >> 17) & 0x1f];
    }
    val |= static_cast<std::uint32_t>(s[si + 0]) << 24;
    d[di + 1] = e.encode[(val >> 22) & 0x1f];
    d[di + 0] = e.encode[(val >> 27) & 0x1f];
    if (e.pad != base32_no_padding) {
        const std::int64_t npad = (remain * 8 / 5) + 1;
        std::int64_t i = npad;
        while (i < 8) {
            d[di + i] = static_cast<std::uint8_t>(e.pad);
            i += 1;
        }
    }
}

inline void base32_encode(const Base32Encoding* e, Slice<std::uint8_t> dst,
                          Slice<std::uint8_t> src) {
    base32_encode(*base32_require(e), dst, src);
}

inline std::string base32_encode_to_string(const Base32Encoding& e,
                                           Slice<std::uint8_t> src) {
    std::string out(static_cast<std::size_t>(base32_encoded_len(e,
        static_cast<std::int64_t>(src.len))), '\0');
    if (out.empty()) {
        return out;
    }
    auto buf = std::make_shared<std::vector<std::uint8_t>>(out.size());
    Slice<std::uint8_t> dst(buf, 0, out.size(), out.size());
    base32_encode(e, dst, src);
    std::size_t i = 0;
    while (i < out.size()) {
        out[i] = static_cast<char>((*buf)[i]);
        i += 1;
    }
    return out;
}

inline std::string base32_encode_to_string(const Base32Encoding* e,
                                           Slice<std::uint8_t> src) {
    return base32_encode_to_string(*base32_require(e), src);
}

// base32_append_encode appends the encoding of src to dst and returns the
// extended slice. go grows dst in place when it has spare capacity; this port
// always returns a fresh buffer, so the values match but the capacity does not.
inline Slice<std::uint8_t> base32_append_encode(const Base32Encoding& e,
                                                Slice<std::uint8_t> dst,
                                                Slice<std::uint8_t> src) {
    const std::int64_t extra = base32_encoded_len(e,
        static_cast<std::int64_t>(src.len));
    const std::size_t total = dst.len + static_cast<std::size_t>(extra);
    auto buf = std::make_shared<std::vector<std::uint8_t>>(total, 0);
    std::size_t i = 0;
    while (i < dst.len) {
        (*buf)[i] = dst[i];
        i += 1;
    }
    Slice<std::uint8_t> out(buf, 0, total, total);
    Slice<std::uint8_t> tail(buf, dst.len, total, total);
    base32_encode(e, tail, src);
    return out;
}

inline Slice<std::uint8_t> base32_append_encode(const Base32Encoding* e,
                                                Slice<std::uint8_t> dst,
                                                Slice<std::uint8_t> src) {
    return base32_append_encode(*base32_require(e), dst, src);
}

// base32_strip_newlines copies src without \r and \n into buf and returns the
// number of bytes written. go allocates this scratch buffer inside Decode; the
// helpers below share one implementation.
inline std::int64_t base32_strip_newlines(std::vector<std::uint8_t>& buf,
                                          Slice<std::uint8_t> src) {
    buf.clear();
    buf.reserve(src.len);
    const std::uint8_t* s = src.buf == nullptr
        ? nullptr : src.buf->data() + src.off;
    std::size_t i = 0;
    while (i < src.len) {
        const std::uint8_t b = s[i];
        if (b != '\r' && b != '\n') {
            buf.push_back(b);
        }
        i += 1;
    }
    return static_cast<std::int64_t>(buf.size());
}

// base32_decode_quantum is go's decode loop over one already newline-stripped
// buffer. it returns the bytes written, whether the end of message padding was
// seen, and the first corrupt input position.
inline std::tuple<std::int64_t, bool, Error> base32_decode(
    const Base32Encoding& e, Slice<std::uint8_t> dst,
    const std::vector<std::uint8_t>& src) {
    std::uint8_t* d = dst.buf == nullptr ? nullptr : dst.buf->data() + dst.off;
    const std::int64_t dcap = static_cast<std::int64_t>(dst.len);
    const std::int64_t olen = static_cast<std::int64_t>(src.size());
    std::int64_t pos = 0;
    std::int64_t dsti = 0;
    std::int64_t n = 0;
    bool end = false;
    while (pos < olen && !end) {
        std::array<std::uint8_t, 8> dbuf{};
        std::int64_t dlen = 8;
        std::int64_t j = 0;
        while (j < 8) {
            if (pos == olen) {
                if (e.pad != base32_no_padding) {
                    return std::make_tuple(n, false,
                        base32_corrupt(olen - (olen - pos) - j));
                }
                dlen = j;
                end = true;
                break;
            }
            const std::uint8_t in = src[static_cast<std::size_t>(pos)];
            pos += 1;
            if (in == static_cast<std::uint8_t>(e.pad) && j >= 2
                && olen - pos < 8) {
                if (olen - pos + j < 7) {
                    return std::make_tuple(n, false, base32_corrupt(olen));
                }
                std::int64_t k = 0;
                while (k < 7 - j) {
                    if (olen - pos > k
                        && src[static_cast<std::size_t>(pos + k)]
                            != static_cast<std::uint8_t>(e.pad)) {
                        return std::make_tuple(n, false,
                            base32_corrupt(olen - (olen - pos) + k - 1));
                    }
                    k += 1;
                }
                dlen = j;
                end = true;
                if (dlen == 1 || dlen == 3 || dlen == 6) {
                    return std::make_tuple(n, false,
                        base32_corrupt(olen - (olen - pos) - 1));
                }
                break;
            }
            dbuf[static_cast<std::size_t>(j)] = e.decode[in];
            if (dbuf[static_cast<std::size_t>(j)] == base32_invalid) {
                return std::make_tuple(n, false,
                    base32_corrupt(olen - (olen - pos) - 1));
            }
            j += 1;
        }
        const std::int64_t wrote = dlen == 8 ? 5
            : dlen == 7 ? 4
            : dlen == 5 ? 3
            : dlen == 4 ? 2
            : dlen == 2 ? 1 : 0;
        if (dsti + wrote > dcap) {
            panic(std::string("index out of range"));
        }
        if (dlen == 8) {
            d[dsti + 4] = static_cast<std::uint8_t>((dbuf[6] << 5) | dbuf[7]);
            n += 1;
        }
        if (dlen == 8 || dlen == 7) {
            d[dsti + 3] = static_cast<std::uint8_t>((dbuf[4] << 7)
                | (dbuf[5] << 2) | (dbuf[6] >> 3));
            n += 1;
        }
        if (dlen == 8 || dlen == 7 || dlen == 5) {
            d[dsti + 2] = static_cast<std::uint8_t>((dbuf[3] << 4)
                | (dbuf[4] >> 1));
            n += 1;
        }
        if (dlen == 8 || dlen == 7 || dlen == 5 || dlen == 4) {
            d[dsti + 1] = static_cast<std::uint8_t>((dbuf[1] << 6)
                | (dbuf[2] << 1) | (dbuf[3] >> 4));
            n += 1;
        }
        if (dlen == 8 || dlen == 7 || dlen == 5 || dlen == 4 || dlen == 2) {
            d[dsti + 0] = static_cast<std::uint8_t>((dbuf[0] << 3)
                | (dbuf[1] >> 2));
            n += 1;
        }
        dsti += 5;
    }
    return std::make_tuple(n, end, Error{});
}

inline std::tuple<std::int64_t, Error> base32_decode(const Base32Encoding& e,
                                                     Slice<std::uint8_t> dst,
                                                     Slice<std::uint8_t> src) {
    std::vector<std::uint8_t> buf;
    base32_strip_newlines(buf, src);
    auto r = base32_decode(e, dst, buf);
    return std::make_tuple(std::get<0>(r), std::get<2>(r));
}

inline std::tuple<std::int64_t, Error> base32_decode(const Base32Encoding* e,
                                                     Slice<std::uint8_t> dst,
                                                     Slice<std::uint8_t> src) {
    return base32_decode(*base32_require(e), dst, src);
}

// base32_decode_string decodes into a fresh byte slice, sized from DecodedLen
// like go's DecodeString.
inline std::tuple<Slice<std::uint8_t>, Error> base32_decode_string(
    const Base32Encoding& e, const std::string& s) {
    std::vector<std::uint8_t> buf;
    buf.reserve(s.size());
    std::size_t i = 0;
    while (i < s.size()) {
        const std::uint8_t b = static_cast<std::uint8_t>(s[i]);
        if (b != '\r' && b != '\n') {
            buf.push_back(b);
        }
        i += 1;
    }
    const std::int64_t cap = base32_decoded_len(e,
        static_cast<std::int64_t>(buf.size()));
    Slice<std::uint8_t> dst = make_slice<std::uint8_t>(cap);
    auto r = base32_decode(e, dst, buf);
    dst.len = static_cast<std::size_t>(std::get<0>(r));
    return std::make_tuple(dst, std::get<2>(r));
}

inline std::tuple<Slice<std::uint8_t>, Error> base32_decode_string(
    const Base32Encoding* e, const std::string& s) {
    return base32_decode_string(*base32_require(e), s);
}

// base32_append_decode appends the decoded src to dst and returns the extended
// slice together with the first corruption error, if any.
inline std::tuple<Slice<std::uint8_t>, Error> base32_append_decode(
    const Base32Encoding& e, Slice<std::uint8_t> dst, Slice<std::uint8_t> src) {
    std::string text;
    if (src.len > 0) {
        text.assign(reinterpret_cast<const char*>(src.buf->data() + src.off),
                    static_cast<std::size_t>(src.len));
    }
    auto r = base32_decode_string(e, text);
    Slice<std::uint8_t> got = std::get<0>(r);
    const std::size_t total = dst.len + got.len;
    auto buf = std::make_shared<std::vector<std::uint8_t>>(total, 0);
    std::size_t i = 0;
    while (i < dst.len) {
        (*buf)[i] = dst[i];
        i += 1;
    }
    i = 0;
    while (i < got.len) {
        (*buf)[dst.len + i] = got[i];
        i += 1;
    }
    return std::make_tuple(Slice<std::uint8_t>(buf, 0, total, total),
                           std::get<1>(r));
}

inline std::tuple<Slice<std::uint8_t>, Error> base32_append_decode(
    const Base32Encoding* e, Slice<std::uint8_t> dst, Slice<std::uint8_t> src) {
    return base32_append_decode(*base32_require(e), dst, src);
}

inline void write_value(std::ostream& out, const Base32Encoding&) {
    out << "{}";
}

} // namespace gocpp

#endif // GOCPP_STD_ENCODING_BASE32_BASE32_HPP
