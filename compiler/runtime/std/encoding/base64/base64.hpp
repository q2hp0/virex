#ifndef GOCPP_STD_ENCODING_BASE64_BASE64_HPP
#define GOCPP_STD_ENCODING_BASE64_BASE64_HPP

// encoding/base64 for c++ emitted by the go to c++ compiler.
//
// an Encoding is a small value record holding the 64 byte alphabet, the 256
// entry decode map, the padding character and the strict flag. the package
// level encodings are immutable singletons, and WithPadding/Strict return
// copies, exactly like go returns pointers to copies.
//
// decoding follows go's decodeQuantum step for step, including the byte
// position in the "illegal base64 data at input byte N" message, the
// tolerance of \r and \n anywhere in the input, and the strict mode
// requirement that the unused trailing bits are zero.


#include <array>
#include <cstdint>
#include <string>
#include <tuple>
#include <vector>

namespace gocpp {

// the padding rune. go spells NoPadding as -1 so a byte comparison against
// the padding character can never match it.
constexpr std::int32_t base64_std_padding = '=';
constexpr std::int32_t base64_no_padding = -1;

struct Base64Encoding {
    std::array<std::uint8_t, 64> encode{};
    std::array<std::uint8_t, 256> decode{};
    std::int32_t pad = base64_std_padding;
    bool strict = false;
};

inline Error base64_corrupt(std::int64_t pos) {
    return new_error("illegal base64 data at input byte "
                     + std::to_string(pos));
}

// the invalid entry of the decode map. every byte that is not in the
// alphabet keeps this value, so a single comparison classifies it.
constexpr std::uint8_t base64_invalid = 0xffu;

inline Base64Encoding base64_build(const std::string& alphabet) {
    if (alphabet.size() != 64) {
        panic(std::string("encoding alphabet is not 64-bytes long"));
    }
    Base64Encoding e;
    e.decode.fill(base64_invalid);
    std::size_t i = 0;
    while (i < 64) {
        const std::uint8_t c = static_cast<std::uint8_t>(alphabet[i]);
        e.encode[i] = c;
        i += 1;
    }
    i = 0;
    while (i < alphabet.size()) {
        const std::uint8_t c = static_cast<std::uint8_t>(alphabet[i]);
        if (c == '\n' || c == '\r') {
            panic(std::string("encoding alphabet contains newline "
                              "character"));
        }
        if (e.decode[c] != base64_invalid) {
            panic(std::string("encoding alphabet includes duplicate "
                              "symbols"));
        }
        e.decode[c] = static_cast<std::uint8_t>(i);
        i += 1;
    }
    return e;
}

inline Base64Encoding* base64_new_encoding(const std::string& alphabet) {
    return new Base64Encoding(base64_build(alphabet));
}

inline const Base64Encoding* base64_require(const Base64Encoding* e) {
    if (e == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
    return e;
}

inline Base64Encoding* base64_with_padding(Base64Encoding enc,
                                           std::int32_t padding) {
    if (padding < base64_no_padding || padding == '\r' || padding == '\n'
        || padding > 0xff) {
        panic(std::string("invalid padding"));
    }
    if (padding != base64_no_padding
        && enc.decode[static_cast<std::size_t>(padding)] != base64_invalid) {
        panic(std::string("padding contained in alphabet"));
    }
    enc.pad = padding;
    return new Base64Encoding(enc);
}

inline Base64Encoding* base64_with_padding(Base64Encoding* enc,
                                           std::int32_t padding) {
    return base64_with_padding(*base64_require(enc), padding);
}

inline Base64Encoding* base64_strict(Base64Encoding enc) {
    enc.strict = true;
    return new Base64Encoding(enc);
}

inline Base64Encoding* base64_strict(Base64Encoding* enc) {
    return base64_strict(*base64_require(enc));
}

inline Base64Encoding* base64_std_encoding() {
    static Base64Encoding* e = base64_new_encoding(
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/");
    return e;
}

inline Base64Encoding* base64_url_encoding() {
    static Base64Encoding* e = base64_new_encoding(
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_");
    return e;
}

inline Base64Encoding* base64_raw_std_encoding() {
    static Base64Encoding* e = base64_with_padding(*base64_std_encoding(),
                                                   base64_no_padding);
    return e;
}

inline Base64Encoding* base64_raw_url_encoding() {
    static Base64Encoding* e = base64_with_padding(*base64_url_encoding(),
                                                   base64_no_padding);
    return e;
}

// --------------------------------------------------------------- lengths

inline std::int64_t base64_encoded_len(const Base64Encoding& e,
                                       std::int64_t n) {
    if (e.pad == base64_no_padding) {
        return n / 3 * 4 + (n % 3 * 8 + 5) / 6;
    }
    return (n + 2) / 3 * 4;
}

inline std::int64_t base64_decoded_len(const Base64Encoding& e,
                                       std::int64_t n) {
    if (e.pad == base64_no_padding) {
        return n * 6 / 8;
    }
    return n / 4 * 3;
}

inline std::int64_t base64_encoded_len(const Base64Encoding* e,
                                       std::int64_t n) {
    return base64_encoded_len(*base64_require(e), n);
}

inline std::int64_t base64_decoded_len(const Base64Encoding* e,
                                       std::int64_t n) {
    return base64_decoded_len(*base64_require(e), n);
}

// --------------------------------------------------------------- encoding

// encode writes EncodedLen(src.len) bytes into dst. go indexes dst directly,
// so a short destination panics with the same index error.
inline void base64_encode(const Base64Encoding& e, Slice<std::uint8_t> dst,
                          Slice<std::uint8_t> src) {
    if (src.len == 0) {
        return;
    }
    const std::int64_t need = base64_encoded_len(
        e, static_cast<std::int64_t>(src.len));
    if (static_cast<std::int64_t>(dst.len) < need) {
        panic(std::string("index out of range"));
    }
    std::size_t di = 0;
    std::size_t si = 0;
    const std::size_t whole = (src.len / 3) * 3;
    while (si < whole) {
        const std::uint32_t val = (static_cast<std::uint32_t>(src[si]) << 16)
            | (static_cast<std::uint32_t>(src[si + 1]) << 8)
            | static_cast<std::uint32_t>(src[si + 2]);
        dst[di] = e.encode[(val >> 18) & 0x3fu];
        dst[di + 1] = e.encode[(val >> 12) & 0x3fu];
        dst[di + 2] = e.encode[(val >> 6) & 0x3fu];
        dst[di + 3] = e.encode[val & 0x3fu];
        si += 3;
        di += 4;
    }
    const std::size_t remain = src.len - si;
    if (remain == 0) {
        return;
    }
    std::uint32_t val = static_cast<std::uint32_t>(src[si]) << 16;
    if (remain == 2) {
        val |= static_cast<std::uint32_t>(src[si + 1]) << 8;
    }
    dst[di] = e.encode[(val >> 18) & 0x3fu];
    dst[di + 1] = e.encode[(val >> 12) & 0x3fu];
    if (remain == 2) {
        dst[di + 2] = e.encode[(val >> 6) & 0x3fu];
        if (e.pad != base64_no_padding) {
            dst[di + 3] = static_cast<std::uint8_t>(e.pad);
        }
    } else if (e.pad != base64_no_padding) {
        dst[di + 2] = static_cast<std::uint8_t>(e.pad);
        dst[di + 3] = static_cast<std::uint8_t>(e.pad);
    }
}

inline void base64_encode(const Base64Encoding* e, Slice<std::uint8_t> dst,
                          Slice<std::uint8_t> src) {
    base64_encode(*base64_require(e), dst, src);
}

inline std::string base64_encode_to_string(const Base64Encoding& e,
                                           Slice<std::uint8_t> src) {
    const std::size_t n = static_cast<std::size_t>(
        base64_encoded_len(e, static_cast<std::int64_t>(src.len)));
    auto vec = std::make_shared<std::vector<std::uint8_t>>(n, 0);
    Slice<std::uint8_t> dst(vec, 0, n, n);
    base64_encode(e, dst, src);
    std::string out;
    out.reserve(n);
    std::size_t i = 0;
    while (i < n) {
        out.push_back(static_cast<char>(vec->at(i)));
        i += 1;
    }
    return out;
}

inline std::string base64_encode_to_string(const Base64Encoding* e,
                                           Slice<std::uint8_t> src) {
    return base64_encode_to_string(*base64_require(e), src);
}

// --------------------------------------------------------------- decoding

// one decoded quantum: how far the source cursor advanced, how many bytes
// were written, and the first error encountered.
struct Base64Quantum {
    std::size_t si = 0;
    std::size_t n = 0;
    Error err;
};

inline Base64Quantum base64_decode_quantum(const Base64Encoding& e,
                                           Slice<std::uint8_t> dst,
                                           std::size_t dn,
                                           Slice<std::uint8_t> src,
                                           std::size_t si) {
    std::uint8_t dbuf[4] = {0, 0, 0, 0};
    std::int64_t dlen = 4;
    Error err;
    std::int64_t j = 0;
    for (; j < 4; j += 1) {
        if (src.len == si) {
            if (j == 0) {
                return Base64Quantum{si, 0, Error{}};
            }
            if (j == 1 || e.pad != base64_no_padding) {
                return Base64Quantum{si, 0, base64_corrupt(
                    static_cast<std::int64_t>(si) - j)};
            }
            dlen = j;
            break;
        }
        const std::uint8_t in = src[si];
        si += 1;
        const std::uint8_t out = e.decode[in];
        if (out != base64_invalid) {
            dbuf[static_cast<std::size_t>(j)] = out;
            continue;
        }
        if (in == '\n' || in == '\r') {
            j -= 1;
            continue;
        }
        if (static_cast<std::int32_t>(in) != e.pad) {
            return Base64Quantum{si, 0, base64_corrupt(
                static_cast<std::int64_t>(si) - 1)};
        }
        // padding: the first pad character is already consumed.
        if (j == 0 || j == 1) {
            return Base64Quantum{si, 0, base64_corrupt(
                static_cast<std::int64_t>(si) - 1)};
        }
        if (j == 2) {
            // "==" is expected, so skip newlines and require the second '='.
            while (si < src.len
                   && (src[si] == '\n' || src[si] == '\r')) {
                si += 1;
            }
            if (si == src.len) {
                return Base64Quantum{si, 0, base64_corrupt(
                    static_cast<std::int64_t>(src.len))};
            }
            if (static_cast<std::int32_t>(src[si]) != e.pad) {
                return Base64Quantum{si, 0, base64_corrupt(
                    static_cast<std::int64_t>(si) - 1)};
            }
            si += 1;
        }
        while (si < src.len && (src[si] == '\n' || src[si] == '\r')) {
            si += 1;
        }
        if (si < src.len) {
            err = base64_corrupt(static_cast<std::int64_t>(si));
        }
        dlen = j;
        break;
    }
    const std::uint32_t val = (static_cast<std::uint32_t>(dbuf[0]) << 18)
        | (static_cast<std::uint32_t>(dbuf[1]) << 12)
        | (static_cast<std::uint32_t>(dbuf[2]) << 6)
        | static_cast<std::uint32_t>(dbuf[3]);
    dbuf[2] = static_cast<std::uint8_t>(val & 0xffu);
    dbuf[1] = static_cast<std::uint8_t>((val >> 8) & 0xffu);
    dbuf[0] = static_cast<std::uint8_t>((val >> 16) & 0xffu);
    const std::size_t wrote = static_cast<std::size_t>(dlen - 1);
    if (dn + wrote > dst.len) {
        panic(std::string("index out of range"));
    }
    if (dlen == 4) {
        dst[dn + 2] = dbuf[2];
        dbuf[2] = 0;
    }
    if (dlen == 4 || dlen == 3) {
        dst[dn + 1] = dbuf[1];
        if (e.strict && dbuf[2] != 0) {
            return Base64Quantum{si, 0, base64_corrupt(
                static_cast<std::int64_t>(si) - 1)};
        }
        dbuf[1] = 0;
    }
    if (dlen >= 2) {
        dst[dn] = dbuf[0];
        if (e.strict && (dbuf[1] != 0 || dbuf[2] != 0)) {
            return Base64Quantum{si, 0, base64_corrupt(
                static_cast<std::int64_t>(si) - 2)};
        }
    }
    return Base64Quantum{si, wrote, err};
}

inline std::tuple<std::int64_t, Error> base64_decode(const Base64Encoding& e,
                                                     Slice<std::uint8_t> dst,
                                                     Slice<std::uint8_t> src) {
    if (src.len == 0) {
        return std::make_tuple(std::int64_t{0}, Error{});
    }
    std::size_t si = 0;
    std::size_t n = 0;
    while (si < src.len) {
        const Base64Quantum q = base64_decode_quantum(e, dst, n, src, si);
        si = q.si;
        n += q.n;
        if (!q.err.is_nil()) {
            return std::make_tuple(static_cast<std::int64_t>(n), q.err);
        }
    }
    return std::make_tuple(static_cast<std::int64_t>(n), Error{});
}

inline std::tuple<std::int64_t, Error> base64_decode(const Base64Encoding* e,
                                                     Slice<std::uint8_t> dst,
                                                     Slice<std::uint8_t> src) {
    return base64_decode(*base64_require(e), dst, src);
}

inline std::tuple<Slice<std::uint8_t>, Error> base64_decode_string(
    const Base64Encoding& e, const std::string& s) {
    const std::size_t want = static_cast<std::size_t>(
        base64_decoded_len(e, static_cast<std::int64_t>(s.size())));
    auto vec = std::make_shared<std::vector<std::uint8_t>>(want, 0);
    Slice<std::uint8_t> dst(vec, 0, want, want);
    auto src_vec = std::make_shared<std::vector<std::uint8_t>>(
        s.begin(), s.end());
    Slice<std::uint8_t> src(src_vec, 0, src_vec->size(), src_vec->size());
    const std::tuple<std::int64_t, Error> out = base64_decode(e, dst, src);
    dst.len = static_cast<std::size_t>(std::get<0>(out));
    return std::make_tuple(dst, std::get<1>(out));
}

inline std::tuple<Slice<std::uint8_t>, Error> base64_decode_string(
    const Base64Encoding* e, const std::string& s) {
    return base64_decode_string(*base64_require(e), s);
}

inline Slice<std::uint8_t> base64_append_encode(
    const Base64Encoding& e, Slice<std::uint8_t> dst,
    Slice<std::uint8_t> src) {
    const std::size_t old_len = dst.len;
    const std::size_t add = static_cast<std::size_t>(
        base64_encoded_len(e, static_cast<std::int64_t>(src.len)));
    auto buf = std::make_shared<std::vector<std::uint8_t>>(old_len + add, 0);
    for (std::size_t i = 0; i < old_len; ++i) {
        (*buf)[i] = dst[i];
    }
    Slice<std::uint8_t> full(buf, 0, old_len + add, old_len + add);
    if (add > 0) {
        Slice<std::uint8_t> tail(buf, old_len, add, add);
        base64_encode(e, tail, src);
    }
    return full;
}

inline Slice<std::uint8_t> base64_append_encode(
    const Base64Encoding* e, Slice<std::uint8_t> dst,
    Slice<std::uint8_t> src) {
    return base64_append_encode(*base64_require(e), dst, src);
}

inline std::tuple<Slice<std::uint8_t>, Error> base64_append_decode(
    const Base64Encoding& e, Slice<std::uint8_t> dst,
    Slice<std::uint8_t> src) {
    const std::size_t old_len = dst.len;
    const std::size_t add = static_cast<std::size_t>(
        base64_decoded_len(e, static_cast<std::int64_t>(src.len)));
    auto buf = std::make_shared<std::vector<std::uint8_t>>(old_len + add, 0);
    for (std::size_t i = 0; i < old_len; ++i) {
        (*buf)[i] = dst[i];
    }
    Slice<std::uint8_t> tail(buf, old_len, add, add);
    const auto dec = base64_decode(e, tail, src);
    const std::size_t n = static_cast<std::size_t>(std::get<0>(dec));
    return std::make_tuple(Slice<std::uint8_t>(buf, 0, old_len + n, old_len + add),
                           std::get<1>(dec));
}

inline std::tuple<Slice<std::uint8_t>, Error> base64_append_decode(
    const Base64Encoding* e, Slice<std::uint8_t> dst,
    Slice<std::uint8_t> src) {
    return base64_append_decode(*base64_require(e), dst, src);
}

inline void write_value(std::ostream& out, const Base64Encoding&) {
    out << "{}";
}

} // namespace gocpp

#endif // GOCPP_STD_ENCODING_BASE64_BASE64_HPP
