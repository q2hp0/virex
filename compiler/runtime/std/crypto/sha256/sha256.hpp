#ifndef GOCPP_STD_CRYPTO_SHA256_SHA256_HPP
#define GOCPP_STD_CRYPTO_SHA256_SHA256_HPP

// crypto/sha256 support for c++ emitted by the go to c++ compiler.

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace gocpp {

// crypto/sha256. the compression function is the fips 180-4 definition, so
// Sum256 matches go without depending on an external crypto library.
inline std::uint32_t sha256_rotr(std::uint32_t x, unsigned n) {
    return (x >> n) | (x << (32 - n));
}

inline std::array<std::uint8_t, 32> sha256_sum256(const Slice<std::uint8_t>& data) {
    static const std::uint32_t k[64] = {
        0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u,
        0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
        0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u,
        0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
        0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu,
        0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
        0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u,
        0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
        0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u,
        0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
        0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u,
        0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
        0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u,
        0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
        0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
        0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u};
    std::uint32_t h[8] = {0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u,
                          0xa54ff53au, 0x510e527fu, 0x9b05688cu,
                          0x1f83d9abu, 0x5be0cd19u};
    std::vector<std::uint8_t> msg;
    msg.reserve(data.len + 72);
    std::size_t i = 0;
    while (i < data.len) {
        msg.push_back(data[i]);
        i += 1;
    }
    const std::uint64_t bit_len = static_cast<std::uint64_t>(data.len) * 8u;
    msg.push_back(0x80);
    while (msg.size() % 64 != 56) {
        msg.push_back(0);
    }
    int shift = 56;
    while (shift >= 0) {
        msg.push_back(static_cast<std::uint8_t>(
            (bit_len >> static_cast<unsigned>(shift)) & 0xffu));
        shift -= 8;
    }
    std::size_t block = 0;
    while (block < msg.size()) {
        std::uint32_t w[64];
        int t = 0;
        while (t < 16) {
            const std::size_t at = block + static_cast<std::size_t>(t) * 4;
            w[t] = (static_cast<std::uint32_t>(msg[at]) << 24)
                | (static_cast<std::uint32_t>(msg[at + 1]) << 16)
                | (static_cast<std::uint32_t>(msg[at + 2]) << 8)
                | static_cast<std::uint32_t>(msg[at + 3]);
            t += 1;
        }
        while (t < 64) {
            const std::uint32_t s0 = sha256_rotr(w[t - 15], 7)
                ^ sha256_rotr(w[t - 15], 18) ^ (w[t - 15] >> 3);
            const std::uint32_t s1 = sha256_rotr(w[t - 2], 17)
                ^ sha256_rotr(w[t - 2], 19) ^ (w[t - 2] >> 10);
            w[t] = w[t - 16] + s0 + w[t - 7] + s1;
            t += 1;
        }
        std::uint32_t a = h[0], b = h[1], c = h[2], d = h[3];
        std::uint32_t e = h[4], f = h[5], g = h[6], hh = h[7];
        t = 0;
        while (t < 64) {
            const std::uint32_t s1 = sha256_rotr(e, 6) ^ sha256_rotr(e, 11)
                ^ sha256_rotr(e, 25);
            const std::uint32_t ch = (e & f) ^ (~e & g);
            const std::uint32_t temp1 = hh + s1 + ch + k[t] + w[t];
            const std::uint32_t s0 = sha256_rotr(a, 2) ^ sha256_rotr(a, 13)
                ^ sha256_rotr(a, 22);
            const std::uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            const std::uint32_t temp2 = s0 + maj;
            hh = g;
            g = f;
            f = e;
            e = d + temp1;
            d = c;
            c = b;
            b = a;
            a = temp1 + temp2;
            t += 1;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d;
        h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
        block += 64;
    }
    std::array<std::uint8_t, 32> out{};
    int j = 0;
    while (j < 8) {
        out[static_cast<std::size_t>(j) * 4] =
            static_cast<std::uint8_t>(h[j] >> 24);
        out[static_cast<std::size_t>(j) * 4 + 1] =
            static_cast<std::uint8_t>(h[j] >> 16);
        out[static_cast<std::size_t>(j) * 4 + 2] =
            static_cast<std::uint8_t>(h[j] >> 8);
        out[static_cast<std::size_t>(j) * 4 + 3] =
            static_cast<std::uint8_t>(h[j]);
        j += 1;
    }
    return out;
}

} // namespace gocpp

#endif // GOCPP_STD_CRYPTO_SHA256_SHA256_HPP
