#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <tuple>

namespace gocpp {

struct GoRc4Cipher {
    std::array<std::uint8_t, 256> s{};
    std::uint8_t i = 0;
    std::uint8_t j = 0;
    std::array<std::uint8_t, 256> key{};
    std::size_t key_len = 0;
    bool unusable = false;
};

inline std::tuple<GoRc4Cipher*, Error> rc4_new_cipher(const Slice<std::uint8_t>& key) {
    const std::size_t k = key.len;
    if (k < 1 || k > 256) {
        std::string msg = "crypto/rc4: invalid key size " + std::to_string(k);
        return std::make_tuple(nullptr, new_error(msg));
    }
    GoRc4Cipher* c = new GoRc4Cipher();
    c->key_len = k;
    for (std::size_t idx = 0; idx < k; ++idx) {
        c->key[idx] = key[idx];
    }
    for (int n = 0; n < 256; ++n) {
        c->s[static_cast<std::size_t>(n)] = static_cast<std::uint8_t>(n);
    }
    std::uint8_t j = 0;
    for (int n = 0; n < 256; ++n) {
        std::uint8_t sn = c->s[static_cast<std::size_t>(n)];
        j = static_cast<std::uint8_t>(j + sn + c->key[static_cast<std::size_t>(n) % k]);
        c->s[static_cast<std::size_t>(n)] = c->s[static_cast<std::size_t>(j)];
        c->s[static_cast<std::size_t>(j)] = sn;
    }
    c->i = 0;
    c->j = 0;
    c->unusable = false;
    return std::make_tuple(c, Error{});
}

inline void rc4_cipher_xor_key_stream(GoRc4Cipher* c, Slice<std::uint8_t> dst,
                                      const Slice<std::uint8_t>& src) {
    if (c == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil pointer dereference"));
    }
    if (dst.len < src.len) {
        panic(std::string("crypto/rc4: dst too small"));
    }
    std::uint8_t i = c->i;
    std::uint8_t j = c->j;
    for (std::size_t n = 0; n < src.len; ++n) {
        i = static_cast<std::uint8_t>(i + 1);
        std::uint8_t si = c->s[static_cast<std::size_t>(i)];
        j = static_cast<std::uint8_t>(j + si);
        std::uint8_t sj = c->s[static_cast<std::size_t>(j)];
        c->s[static_cast<std::size_t>(i)] = sj;
        c->s[static_cast<std::size_t>(j)] = si;
        std::uint8_t kbyte = c->s[static_cast<std::size_t>(
            static_cast<std::uint8_t>(si + sj))];
        dst[n] = static_cast<std::uint8_t>(src[n] ^ kbyte);
    }
    c->i = i;
    c->j = j;
}

inline void rc4_cipher_reset(GoRc4Cipher* c) {
    if (c == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil pointer dereference"));
    }
    // deprecated in go: zeros key data and makes cipher unusable.
    for (auto& b : c->key) b = 0;
    for (auto& b : c->s) b = 0;
    c->i = 0;
    c->j = 0;
    c->key_len = 0;
    c->unusable = true;
}

} // namespace gocpp
