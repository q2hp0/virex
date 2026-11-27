#ifndef GOCPP_STD_HASH_HASH_HPP
#define GOCPP_STD_HASH_HASH_HPP

// streaming hash support for c++ emitted by the go to c++ compiler.
//
// go's crypto packages expose their state through the hash.Hash interface.
// the subset has no interface values here, so hash.Hash is modelled as a small
// copyable record holding a shared core. copies share the same core, exactly
// like copying an interface value shares the concrete state behind it.
//
// md5, sha1, sha256, sha384, and sha512 are implemented from rfc 1321 and
// fips 180-4, crc32/crc64 with go's reflected table loop, and fnv from the
// fowler-noll-vo reference, so every digest matches go without any external
// crypto library.


#include <array>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <fcntl.h>
#include <memory>
#include <mutex>
#include <tuple>
#include <unistd.h>
#include <vector>

namespace gocpp {

// ------------------------------------------------------------- crc32 tables

struct Crc32Table {
    std::array<std::uint32_t, 256> t{};
    std::uint32_t poly = 0;
};

inline Crc32Table* crc32_make_table(std::uint32_t poly) {
    Crc32Table* tab = new Crc32Table();
    tab->poly = poly;
    std::uint32_t i = 0;
    while (i < 256) {
        std::uint32_t c = i;
        int k = 0;
        while (k < 8) {
            if ((c & 1u) != 0) {
                c = (c >> 1) ^ poly;
            } else {
                c >>= 1;
            }
            k += 1;
        }
        tab->t[i] = c;
        i += 1;
    }
    return tab;
}

inline Crc32Table* crc32_table_ieee() {
    static Crc32Table* tab = crc32_make_table(0xedb88320u);
    return tab;
}

inline Crc32Table* crc32_table_castagnoli() {
    static Crc32Table* tab = crc32_make_table(0x82f63b78u);
    return tab;
}

inline Crc32Table* crc32_table_koopman() {
    static Crc32Table* tab = crc32_make_table(0xeb31d82eu);
    return tab;
}

inline void crc32_table_check(const Crc32Table* tab) {
    if (tab == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
}

// ------------------------------------------------------------- crc64 tables

// go's crc64 table is 256 uint64 entries. ECMA and ISO are the two standard
// polynomials, both written in reflected form.
struct Crc64Table {
    std::array<std::uint64_t, 256> t{};
    std::uint64_t poly = 0;
};

inline Crc64Table* crc64_make_table(std::uint64_t poly) {
    Crc64Table* tab = new Crc64Table();
    tab->poly = poly;
    std::uint64_t i = 0;
    while (i < 256) {
        std::uint64_t c = i;
        int k = 0;
        while (k < 8) {
            if ((c & 1u) != 0) {
                c = (c >> 1) ^ poly;
            } else {
                c >>= 1;
            }
            k += 1;
        }
        tab->t[static_cast<std::size_t>(i)] = c;
        i += 1;
    }
    return tab;
}

inline Crc64Table* crc64_table_ecma() {
    static Crc64Table* tab = crc64_make_table(0xc96c5795d7870f42ull);
    return tab;
}

inline Crc64Table* crc64_table_iso() {
    static Crc64Table* tab = crc64_make_table(0xd800000000000000ull);
    return tab;
}

inline void crc64_table_check(const Crc64Table* tab) {
    if (tab == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
}

// ---------------------------------------------------------------- hash core

// the dynamic kind of a hash. the first three share the 64 byte block layout.
enum HashKind {
    hash_kind_md5 = 0,
    hash_kind_sha256 = 1,
    hash_kind_sha224 = 2,
    hash_kind_crc32 = 3,
    hash_kind_crc64 = 4,
    hash_kind_fnv32 = 5,
    hash_kind_fnv32a = 6,
    hash_kind_fnv64 = 7,
    hash_kind_fnv64a = 8,
    hash_kind_fnv128 = 9,
    hash_kind_fnv128a = 10,
    hash_kind_sha1 = 11,
    hash_kind_sha512 = 12,
    hash_kind_sha384 = 13,
    hash_kind_sha512_224 = 14,
    hash_kind_sha512_256 = 15,
    hash_kind_adler32 = 16,
    // hmac wraps another hash. the inner and outer states are separate cores
    // so hmac can share the streaming HashState interface.
    hash_kind_hmac = 17,
    // sha3 uses the keccak-f[1600] sponge (fips 202).
    hash_kind_sha3_224 = 18,
    hash_kind_sha3_256 = 19,
    hash_kind_sha3_384 = 20,
    hash_kind_sha3_512 = 21,
};

struct HashCore {
    int kind = hash_kind_md5;
    std::uint32_t md5_h[4] = {0x67452301u, 0xefcdab89u, 0x98badcfeu,
                              0x10325476u};
    std::uint32_t sha_h[8] = {0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u,
                              0xa54ff53au, 0x510e527fu, 0x9b05688cu,
                              0x1f83d9abu, 0x5be0cd19u};
    std::uint32_t sha1_h[5] = {0x67452301u, 0xefcdab89u, 0x98badcfeu,
                               0x10325476u, 0xc3d2e1f0u};
    std::uint64_t sha512_h[8] = {0x6a09e667f3bcc908ull,
                                 0xbb67ae8584caa73bull,
                                 0x3c6ef372fe94f82bull,
                                 0xa54ff53a5f1d36f1ull,
                                 0x510e527fade682d1ull,
                                 0x9b05688c2b3e6c1full,
                                 0x1f83d9abfb41bd6bull,
                                 0x5be0cd19137e2179ull};
    std::uint32_t crc = 0xffffffffu;
    Crc32Table* crc_table = nullptr;
    std::uint64_t crc64 = 0xffffffffffffffffull;
    Crc64Table* crc64_table = nullptr;
    // fnv keeps a 32 or 64 bit word in fnv, and the two 64 bit halves of the
    // 128 bit variants in fnv_hi/fnv.
    std::uint64_t fnv = 0;
    std::uint64_t fnv_hi = 0;
    // adler32 keeps the two running sums, which are both below 65521.
    std::uint32_t adler_a = 1;
    std::uint32_t adler_b = 0;
    std::uint64_t total = 0;
    // sha512 works on 128 byte blocks, so the shared buffer is that wide.
    std::uint8_t buf[128] = {};
    std::size_t buf_len = 0;
    // sha3/keccak sponge state (1600 bits), rate, and digest size in bytes.
    std::uint64_t keccak[25] = {};
    std::size_t keccak_rate = 0;
    std::size_t keccak_out = 0;
    // hmac keeps the running inner hash, the outer hash primed with the opad,
    // and both pads for Reset.
    std::shared_ptr<HashCore> hmac_inner;
    std::shared_ptr<HashCore> hmac_outer;
    std::shared_ptr<std::vector<std::uint8_t>> hmac_ipad;
    std::shared_ptr<std::vector<std::uint8_t>> hmac_opad;
    std::size_t hmac_block = 64;
};

struct HashState {
    std::shared_ptr<HashCore> core;
};

inline void hash_check(const HashState& h) {
    if (h.core == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
}

// ------------------------------------------------------------ compression

inline std::uint32_t hash_md5_rotl(std::uint32_t x, unsigned c) {
    return (x << c) | (x >> (32 - c));
}

inline void md5_compress(std::uint32_t h[4], const std::uint8_t p[64]) {
    static const std::uint32_t shift[64] = {
        7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22,
        5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20,
        4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23,
        6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21};
    static const std::uint32_t table[64] = {
        0xd76aa478u, 0xe8c7b756u, 0x242070dbu, 0xc1bdceeeu,
        0xf57c0fafu, 0x4787c62au, 0xa8304613u, 0xfd469501u,
        0x698098d8u, 0x8b44f7afu, 0xffff5bb1u, 0x895cd7beu,
        0x6b901122u, 0xfd987193u, 0xa679438eu, 0x49b40821u,
        0xf61e2562u, 0xc040b340u, 0x265e5a51u, 0xe9b6c7aau,
        0xd62f105du, 0x02441453u, 0xd8a1e681u, 0xe7d3fbc8u,
        0x21e1cde6u, 0xc33707d6u, 0xf4d50d87u, 0x455a14edu,
        0xa9e3e905u, 0xfcefa3f8u, 0x676f02d9u, 0x8d2a4c8au,
        0xfffa3942u, 0x8771f681u, 0x6d9d6122u, 0xfde5380cu,
        0xa4beea44u, 0x4bdecfa9u, 0xf6bb4b60u, 0xbebfbc70u,
        0x289b7ec6u, 0xeaa127fau, 0xd4ef3085u, 0x04881d05u,
        0xd9d4d039u, 0xe6db99e5u, 0x1fa27cf8u, 0xc4ac5665u,
        0xf4292244u, 0x432aff97u, 0xab9423a7u, 0xfc93a039u,
        0x655b59c3u, 0x8f0ccc92u, 0xffeff47du, 0x85845dd1u,
        0x6fa87e4fu, 0xfe2ce6e0u, 0xa3014314u, 0x4e0811a1u,
        0xf7537e82u, 0xbd3af235u, 0x2ad7d2bbu, 0xeb86d391u};
    std::uint32_t m[16];
    int t = 0;
    while (t < 16) {
        const std::size_t at = static_cast<std::size_t>(t) * 4;
        m[t] = static_cast<std::uint32_t>(p[at])
            | (static_cast<std::uint32_t>(p[at + 1]) << 8)
            | (static_cast<std::uint32_t>(p[at + 2]) << 16)
            | (static_cast<std::uint32_t>(p[at + 3]) << 24);
        t += 1;
    }
    std::uint32_t a = h[0], b = h[1], c = h[2], d = h[3];
    t = 0;
    while (t < 64) {
        std::uint32_t f = 0;
        int g = 0;
        if (t < 16) {
            f = (b & c) | (~b & d);
            g = t;
        } else if (t < 32) {
            f = (d & b) | (~d & c);
            g = (5 * t + 1) % 16;
        } else if (t < 48) {
            f = b ^ c ^ d;
            g = (3 * t + 5) % 16;
        } else {
            f = c ^ (b | ~d);
            g = (7 * t) % 16;
        }
        const std::uint32_t next = d;
        d = c;
        c = b;
        b = b + hash_md5_rotl(a + f + table[t] + m[g], shift[t]);
        a = next;
        t += 1;
    }
    h[0] += a;
    h[1] += b;
    h[2] += c;
    h[3] += d;
}

inline std::uint32_t hash_sha256_rotr(std::uint32_t x, unsigned n) {
    return (x >> n) | (x << (32 - n));
}

inline void sha256_compress(std::uint32_t h[8], const std::uint8_t p[64]) {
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
    std::uint32_t w[64];
    int t = 0;
    while (t < 16) {
        const std::size_t at = static_cast<std::size_t>(t) * 4;
        w[t] = (static_cast<std::uint32_t>(p[at]) << 24)
            | (static_cast<std::uint32_t>(p[at + 1]) << 16)
            | (static_cast<std::uint32_t>(p[at + 2]) << 8)
            | static_cast<std::uint32_t>(p[at + 3]);
        t += 1;
    }
    while (t < 64) {
        const std::uint32_t s0 = hash_sha256_rotr(w[t - 15], 7)
            ^ hash_sha256_rotr(w[t - 15], 18) ^ (w[t - 15] >> 3);
        const std::uint32_t s1 = hash_sha256_rotr(w[t - 2], 17)
            ^ hash_sha256_rotr(w[t - 2], 19) ^ (w[t - 2] >> 10);
        w[t] = w[t - 16] + s0 + w[t - 7] + s1;
        t += 1;
    }
    std::uint32_t a = h[0], b = h[1], c = h[2], d = h[3];
    std::uint32_t e = h[4], f = h[5], g = h[6], hh = h[7];
    t = 0;
    while (t < 64) {
        const std::uint32_t s1 = hash_sha256_rotr(e, 6) ^ hash_sha256_rotr(e, 11)
            ^ hash_sha256_rotr(e, 25);
        const std::uint32_t ch = (e & f) ^ (~e & g);
        const std::uint32_t temp1 = hh + s1 + ch + k[t] + w[t];
        const std::uint32_t s0 = hash_sha256_rotr(a, 2) ^ hash_sha256_rotr(a, 13)
            ^ hash_sha256_rotr(a, 22);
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
    h[0] += a;
    h[1] += b;
    h[2] += c;
    h[3] += d;
    h[4] += e;
    h[5] += f;
    h[6] += g;
    h[7] += hh;
}

inline std::uint32_t hash_sha1_rotl(std::uint32_t x, unsigned c) {
    return (x << c) | (x >> (32 - c));
}

inline void sha1_compress(std::uint32_t h[5], const std::uint8_t p[64]) {
    std::uint32_t w[80];
    int t = 0;
    while (t < 16) {
        const std::size_t at = static_cast<std::size_t>(t) * 4;
        w[t] = (static_cast<std::uint32_t>(p[at]) << 24)
            | (static_cast<std::uint32_t>(p[at + 1]) << 16)
            | (static_cast<std::uint32_t>(p[at + 2]) << 8)
            | static_cast<std::uint32_t>(p[at + 3]);
        t += 1;
    }
    while (t < 80) {
        w[t] = hash_sha1_rotl(w[t - 3] ^ w[t - 8] ^ w[t - 14] ^ w[t - 16], 1);
        t += 1;
    }
    std::uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
    t = 0;
    while (t < 80) {
        std::uint32_t f = 0;
        std::uint32_t k = 0;
        if (t < 20) {
            f = (b & c) | (~b & d);
            k = 0x5a827999u;
        } else if (t < 40) {
            f = b ^ c ^ d;
            k = 0x6ed9eba1u;
        } else if (t < 60) {
            f = (b & c) | (b & d) | (c & d);
            k = 0x8f1bbcdcu;
        } else {
            f = b ^ c ^ d;
            k = 0xca62c1d6u;
        }
        const std::uint32_t temp = hash_sha1_rotl(a, 5) + f + e + k + w[t];
        e = d;
        d = c;
        c = hash_sha1_rotl(b, 30);
        b = a;
        a = temp;
        t += 1;
    }
    h[0] += a;
    h[1] += b;
    h[2] += c;
    h[3] += d;
    h[4] += e;
}

inline std::uint64_t hash_sha512_rotr(std::uint64_t x, unsigned n) {
    return (x >> n) | (x << (64 - n));
}

inline void sha512_compress(std::uint64_t h[8], const std::uint8_t p[128]) {
    static const std::uint64_t k[80] = {
        0x428a2f98d728ae22ull, 0x7137449123ef65cdull,
        0xb5c0fbcfec4d3b2full, 0xe9b5dba58189dbbcull,
        0x3956c25bf348b538ull, 0x59f111f1b605d019ull,
        0x923f82a4af194f9bull, 0xab1c5ed5da6d8118ull,
        0xd807aa98a3030242ull, 0x12835b0145706fbeull,
        0x243185be4ee4b28cull, 0x550c7dc3d5ffb4e2ull,
        0x72be5d74f27b896full, 0x80deb1fe3b1696b1ull,
        0x9bdc06a725c71235ull, 0xc19bf174cf692694ull,
        0xe49b69c19ef14ad2ull, 0xefbe4786384f25e3ull,
        0x0fc19dc68b8cd5b5ull, 0x240ca1cc77ac9c65ull,
        0x2de92c6f592b0275ull, 0x4a7484aa6ea6e483ull,
        0x5cb0a9dcbd41fbd4ull, 0x76f988da831153b5ull,
        0x983e5152ee66dfabull, 0xa831c66d2db43210ull,
        0xb00327c898fb213full, 0xbf597fc7beef0ee4ull,
        0xc6e00bf33da88fc2ull, 0xd5a79147930aa725ull,
        0x06ca6351e003826full, 0x142929670a0e6e70ull,
        0x27b70a8546d22ffcull, 0x2e1b21385c26c926ull,
        0x4d2c6dfc5ac42aedull, 0x53380d139d95b3dfull,
        0x650a73548baf63deull, 0x766a0abb3c77b2a8ull,
        0x81c2c92e47edaee6ull, 0x92722c851482353bull,
        0xa2bfe8a14cf10364ull, 0xa81a664bbc423001ull,
        0xc24b8b70d0f89791ull, 0xc76c51a30654be30ull,
        0xd192e819d6ef5218ull, 0xd69906245565a910ull,
        0xf40e35855771202aull, 0x106aa07032bbd1b8ull,
        0x19a4c116b8d2d0c8ull, 0x1e376c085141ab53ull,
        0x2748774cdf8eeb99ull, 0x34b0bcb5e19b48a8ull,
        0x391c0cb3c5c95a63ull, 0x4ed8aa4ae3418acbull,
        0x5b9cca4f7763e373ull, 0x682e6ff3d6b2b8a3ull,
        0x748f82ee5defb2fcull, 0x78a5636f43172f60ull,
        0x84c87814a1f0ab72ull, 0x8cc702081a6439ecull,
        0x90befffa23631e28ull, 0xa4506cebde82bde9ull,
        0xbef9a3f7b2c67915ull, 0xc67178f2e372532bull,
        0xca273eceea26619cull, 0xd186b8c721c0c207ull,
        0xeada7dd6cde0eb1eull, 0xf57d4f7fee6ed178ull,
        0x06f067aa72176fbaull, 0x0a637dc5a2c898a6ull,
        0x113f9804bef90daeull, 0x1b710b35131c471bull,
        0x28db77f523047d84ull, 0x32caab7b40c72493ull,
        0x3c9ebe0a15c9bebcull, 0x431d67c49c100d4cull,
        0x4cc5d4becb3e42b6ull, 0x597f299cfc657e2aull,
        0x5fcb6fab3ad6faecull, 0x6c44198c4a475817ull};
    std::uint64_t w[80];
    int t = 0;
    while (t < 16) {
        const std::size_t at = static_cast<std::size_t>(t) * 8;
        std::uint64_t word = 0;
        int b = 0;
        while (b < 8) {
            word = (word << 8) | static_cast<std::uint64_t>(p[at
                + static_cast<std::size_t>(b)]);
            b += 1;
        }
        w[t] = word;
        t += 1;
    }
    while (t < 80) {
        const std::uint64_t s0 = hash_sha512_rotr(w[t - 15], 1)
            ^ hash_sha512_rotr(w[t - 15], 8) ^ (w[t - 15] >> 7);
        const std::uint64_t s1 = hash_sha512_rotr(w[t - 2], 19)
            ^ hash_sha512_rotr(w[t - 2], 61) ^ (w[t - 2] >> 6);
        w[t] = w[t - 16] + s0 + w[t - 7] + s1;
        t += 1;
    }
    std::uint64_t a = h[0], b = h[1], c = h[2], d = h[3];
    std::uint64_t e = h[4], f = h[5], g = h[6], hh = h[7];
    t = 0;
    while (t < 80) {
        const std::uint64_t s1 = hash_sha512_rotr(e, 14)
            ^ hash_sha512_rotr(e, 18) ^ hash_sha512_rotr(e, 41);
        const std::uint64_t ch = (e & f) ^ (~e & g);
        const std::uint64_t temp1 = hh + s1 + ch + k[t] + w[t];
        const std::uint64_t s0 = hash_sha512_rotr(a, 28)
            ^ hash_sha512_rotr(a, 34) ^ hash_sha512_rotr(a, 39);
        const std::uint64_t maj = (a & b) ^ (a & c) ^ (b & c);
        const std::uint64_t temp2 = s0 + maj;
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
    h[0] += a;
    h[1] += b;
    h[2] += c;
    h[3] += d;
    h[4] += e;
    h[5] += f;
    h[6] += g;
    h[7] += hh;
}

// ------------------------------------------------------------- keccak / sha3

inline bool hash_is_sha3_kind(int kind) {
    return kind == hash_kind_sha3_224 || kind == hash_kind_sha3_256
        || kind == hash_kind_sha3_384 || kind == hash_kind_sha3_512;
}

inline std::uint64_t keccak_rotl64(std::uint64_t x, unsigned n) {
    n &= 63u;
    if (n == 0) return x;
    return (x << n) | (x >> (64u - n));
}

inline void keccak_f1600(std::uint64_t a[25]) {
    static const std::uint64_t rc[24] = {
        0x0000000000000001ull, 0x0000000000008082ull, 0x800000000000808aull,
        0x8000000080008000ull, 0x000000000000808bull, 0x0000000080000001ull,
        0x8000000080008081ull, 0x8000000000008009ull, 0x000000000000008aull,
        0x0000000000000088ull, 0x0000000080008009ull, 0x000000008000000aull,
        0x000000008000808bull, 0x800000000000008bull, 0x8000000000008089ull,
        0x8000000000008003ull, 0x8000000000008002ull, 0x8000000000000080ull,
        0x000000000000800aull, 0x800000008000000aull, 0x8000000080008081ull,
        0x8000000000008080ull, 0x0000000080000001ull, 0x8000000080008008ull};
    static const unsigned rot[25] = {
        0u, 1u, 62u, 28u, 27u, 36u, 44u, 6u, 55u, 20u, 3u, 10u, 43u, 25u, 39u,
        41u, 45u, 15u, 21u, 8u, 18u, 2u, 61u, 56u, 14u};
    static const int pi[25] = {
        0, 10, 20, 5, 15, 16, 1, 11, 21, 6, 7, 17, 2, 12, 22,
        23, 8, 18, 3, 13, 14, 24, 9, 19, 4};
    for (int round = 0; round < 24; ++round) {
        std::uint64_t c0 = a[0] ^ a[5] ^ a[10] ^ a[15] ^ a[20];
        std::uint64_t c1 = a[1] ^ a[6] ^ a[11] ^ a[16] ^ a[21];
        std::uint64_t c2 = a[2] ^ a[7] ^ a[12] ^ a[17] ^ a[22];
        std::uint64_t c3 = a[3] ^ a[8] ^ a[13] ^ a[18] ^ a[23];
        std::uint64_t c4 = a[4] ^ a[9] ^ a[14] ^ a[19] ^ a[24];
        std::uint64_t d0 = c4 ^ keccak_rotl64(c1, 1);
        std::uint64_t d1 = c0 ^ keccak_rotl64(c2, 1);
        std::uint64_t d2 = c1 ^ keccak_rotl64(c3, 1);
        std::uint64_t d3 = c2 ^ keccak_rotl64(c4, 1);
        std::uint64_t d4 = c3 ^ keccak_rotl64(c0, 1);
        a[0] ^= d0; a[5] ^= d0; a[10] ^= d0; a[15] ^= d0; a[20] ^= d0;
        a[1] ^= d1; a[6] ^= d1; a[11] ^= d1; a[16] ^= d1; a[21] ^= d1;
        a[2] ^= d2; a[7] ^= d2; a[12] ^= d2; a[17] ^= d2; a[22] ^= d2;
        a[3] ^= d3; a[8] ^= d3; a[13] ^= d3; a[18] ^= d3; a[23] ^= d3;
        a[4] ^= d4; a[9] ^= d4; a[14] ^= d4; a[19] ^= d4; a[24] ^= d4;
        std::uint64_t b[25];
        for (int i = 0; i < 25; ++i) {
            b[pi[i]] = keccak_rotl64(a[i], rot[i]);
        }
        for (int y = 0; y < 25; y += 5) {
            std::uint64_t t0 = b[y + 0];
            std::uint64_t t1 = b[y + 1];
            std::uint64_t t2 = b[y + 2];
            std::uint64_t t3 = b[y + 3];
            std::uint64_t t4 = b[y + 4];
            a[y + 0] = t0 ^ ((~t1) & t2);
            a[y + 1] = t1 ^ ((~t2) & t3);
            a[y + 2] = t2 ^ ((~t3) & t4);
            a[y + 3] = t3 ^ ((~t4) & t0);
            a[y + 4] = t4 ^ ((~t0) & t1);
        }
        a[0] ^= rc[round];
    }
}

inline void keccak_absorb_block(HashCore& c, const std::uint8_t* p) {
    // xor rate bytes into state (little-endian lanes) then permute.
    std::size_t lanes = c.keccak_rate / 8;
    for (std::size_t i = 0; i < lanes; ++i) {
        std::uint64_t w = 0;
        for (std::size_t b = 0; b < 8; ++b) {
            w |= static_cast<std::uint64_t>(p[i * 8 + b]) << (8 * b);
        }
        c.keccak[i] ^= w;
    }
    keccak_f1600(c.keccak);
}

inline void keccak_update(HashCore& c, const std::uint8_t* p, std::size_t n) {
    const std::size_t rate = c.keccak_rate;
    std::size_t at = 0;
    if (c.buf_len > 0) {
        std::size_t take = rate - c.buf_len;
        if (take > n) take = n;
        std::memcpy(c.buf + c.buf_len, p, take);
        c.buf_len += take;
        at += take;
        if (c.buf_len == rate) {
            keccak_absorb_block(c, c.buf);
            c.buf_len = 0;
        }
    }
    while (at + rate <= n) {
        keccak_absorb_block(c, p + at);
        at += rate;
    }
    if (at < n) {
        std::size_t rem = n - at;
        std::memcpy(c.buf, p + at, rem);
        c.buf_len = rem;
    }
    c.total += n;
}

inline void keccak_finalize_domain(HashCore& c, std::uint8_t domain) {
    std::uint8_t pad[200] = {};
    if (c.buf_len > 0) {
        std::memcpy(pad, c.buf, c.buf_len);
    }
    pad[c.buf_len] ^= domain;
    pad[c.keccak_rate - 1] ^= 0x80;
    keccak_absorb_block(c, pad);
    c.buf_len = 0;
}

inline void keccak_finalize(HashCore& c) {
    // sha3 domain separation: 0x06, pad10*1 to rate.
    keccak_finalize_domain(c, 0x06);
}

inline void keccak_squeeze_fixed(const HashCore& c, std::vector<std::uint8_t>& out) {
    // squeeze keccak_out bytes from state (little-endian lanes). rate is
    // always >= output size for sha3-224/256/384/512.
    std::uint8_t block[200] = {};
    std::size_t lanes = c.keccak_rate / 8;
    for (std::size_t i = 0; i < lanes; ++i) {
        std::uint64_t w = c.keccak[i];
        for (std::size_t b = 0; b < 8; ++b) {
            block[i * 8 + b] = static_cast<std::uint8_t>((w >> (8 * b)) & 0xffu);
        }
    }
    for (std::size_t i = 0; i < c.keccak_out; ++i) {
        out.push_back(block[i]);
    }
}

inline void keccak_squeeze_n(HashCore& c, std::vector<std::uint8_t>& out,
                             std::size_t want) {
    std::size_t produced = 0;
    while (produced < want) {
        std::uint8_t block[200] = {};
        std::size_t lanes = c.keccak_rate / 8;
        for (std::size_t i = 0; i < lanes; ++i) {
            std::uint64_t w = c.keccak[i];
            for (std::size_t b = 0; b < 8; ++b) {
                block[i * 8 + b] = static_cast<std::uint8_t>((w >> (8 * b)) & 0xffu);
            }
        }
        std::size_t take = c.keccak_rate;
        if (take > want - produced) take = want - produced;
        for (std::size_t i = 0; i < take; ++i) {
            out.push_back(block[i]);
        }
        produced += take;
        if (produced < want) {
            keccak_f1600(c.keccak);
        }
    }
}

// ---------------------------------------------------------------- lifecycle

inline void hash_reset_core(HashCore& c) {
    c.total = 0;
    c.buf_len = 0;
    if (c.kind == hash_kind_md5) {
        c.md5_h[0] = 0x67452301u;
        c.md5_h[1] = 0xefcdab89u;
        c.md5_h[2] = 0x98badcfeu;
        c.md5_h[3] = 0x10325476u;
    } else if (c.kind == hash_kind_sha256) {
        static const std::uint32_t iv[8] = {
            0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
            0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u};
        int i = 0;
        while (i < 8) {
            c.sha_h[i] = iv[i];
            i += 1;
        }
    } else if (c.kind == hash_kind_sha224) {
        static const std::uint32_t iv[8] = {
            0xc1059ed8u, 0x367cd507u, 0x3070dd17u, 0xf70e5939u,
            0xffc00b31u, 0x68581511u, 0x64f98fa7u, 0xbefa4fa4u};
        int i = 0;
        while (i < 8) {
            c.sha_h[i] = iv[i];
            i += 1;
        }
    } else if (c.kind == hash_kind_sha1) {
        c.sha1_h[0] = 0x67452301u;
        c.sha1_h[1] = 0xefcdab89u;
        c.sha1_h[2] = 0x98badcfeu;
        c.sha1_h[3] = 0x10325476u;
        c.sha1_h[4] = 0xc3d2e1f0u;
    } else if (c.kind == hash_kind_sha512) {
        static const std::uint64_t iv[8] = {
            0x6a09e667f3bcc908ull, 0xbb67ae8584caa73bull,
            0x3c6ef372fe94f82bull, 0xa54ff53a5f1d36f1ull,
            0x510e527fade682d1ull, 0x9b05688c2b3e6c1full,
            0x1f83d9abfb41bd6bull, 0x5be0cd19137e2179ull};
        int i = 0;
        while (i < 8) {
            c.sha512_h[i] = iv[i];
            i += 1;
        }
    } else if (c.kind == hash_kind_sha384) {
        static const std::uint64_t iv[8] = {
            0xcbbb9d5dc1059ed8ull, 0x629a292a367cd507ull,
            0x9159015a3070dd17ull, 0x152fecd8f70e5939ull,
            0x67332667ffc00b31ull, 0x8eb44a8768581511ull,
            0xdb0c2e0d64f98fa7ull, 0x47b5481dbefa4fa4ull};
        int i = 0;
        while (i < 8) {
            c.sha512_h[i] = iv[i];
            i += 1;
        }
    } else if (c.kind == hash_kind_sha512_224) {
        static const std::uint64_t iv[8] = {
            0x8c3d37c819544da2ull, 0x73e1996689dcd4d6ull,
            0x1dfab7ae32ff9c82ull, 0x679dd514582f9fcfull,
            0x0f6d2b697bd44da8ull, 0x77e36f7304c48942ull,
            0x3f9d85a86a1d36c8ull, 0x1112e6ad91d692a1ull};
        int i = 0;
        while (i < 8) {
            c.sha512_h[i] = iv[i];
            i += 1;
        }
    } else if (c.kind == hash_kind_sha512_256) {
        static const std::uint64_t iv[8] = {
            0x22312194fc2bf72cull, 0x9f555fa3c84c64c2ull,
            0x2393b86b6f53b151ull, 0x963877195940eabdull,
            0x96283ee2a88effe3ull, 0xbe5e1e2553863992ull,
            0x2b0199fc2c85b8aaull, 0x0eb72ddc81c52ca2ull};
        int i = 0;
        while (i < 8) {
            c.sha512_h[i] = iv[i];
            i += 1;
        }
    } else if (c.kind == hash_kind_adler32) {
        c.adler_a = 1;
        c.adler_b = 0;
    } else if (c.kind == hash_kind_fnv32 || c.kind == hash_kind_fnv32a) {
        c.fnv = 2166136261u;
    } else if (c.kind == hash_kind_fnv64 || c.kind == hash_kind_fnv64a) {
        c.fnv = 14695981039346656037ull;
    } else if (c.kind == hash_kind_fnv128 || c.kind == hash_kind_fnv128a) {
        c.fnv_hi = 0x6c62272e07bb0142ull;
        c.fnv = 0x62b821756295c58dull;
    } else if (hash_is_sha3_kind(c.kind)) {
        for (int i = 0; i < 25; ++i) c.keccak[i] = 0;
        if (c.kind == hash_kind_sha3_224) { c.keccak_rate = 144; c.keccak_out = 28; }
        else if (c.kind == hash_kind_sha3_256) { c.keccak_rate = 136; c.keccak_out = 32; }
        else if (c.kind == hash_kind_sha3_384) { c.keccak_rate = 104; c.keccak_out = 48; }
        else { c.keccak_rate = 72; c.keccak_out = 64; }
    } else {
        c.crc = 0xffffffffu;
        c.crc64 = 0xffffffffffffffffull;
    }
}

inline HashState hash_new(int kind) {
    HashState h;
    h.core = std::make_shared<HashCore>();
    h.core->kind = kind;
    hash_reset_core(*h.core);
    return h;
}

inline HashState md5_new() { return hash_new(hash_kind_md5); }

inline HashState sha256_new(bool is224) {
    return hash_new(is224 ? hash_kind_sha224 : hash_kind_sha256);
}

inline HashState crc32_new(Crc32Table* tab) {
    crc32_table_check(tab);
    HashState h = hash_new(hash_kind_crc32);
    h.core->crc_table = tab;
    return h;
}

inline HashState crc32_new_ieee() { return crc32_new(crc32_table_ieee()); }

inline HashState crc64_new(Crc64Table* tab) {
    crc64_table_check(tab);
    HashState h = hash_new(hash_kind_crc64);
    h.core->crc64_table = tab;
    return h;
}

// fnv-1 multiplies before the xor, fnv-1a xors before the multiply. the 128
// bit variants work on a two word state and need a full 64x64 product.
inline void fnv128_step(std::uint64_t& hi, std::uint64_t& lo,
                        std::uint8_t c, bool xor_first) {
    const std::uint64_t prime128_lower = 0x13bull;
    if (xor_first) {
        lo ^= static_cast<std::uint64_t>(c);
    }
    const unsigned __int128 product =
        static_cast<unsigned __int128>(prime128_lower) * lo;
    std::uint64_t new_hi = static_cast<std::uint64_t>(product >> 64);
    const std::uint64_t new_lo = static_cast<std::uint64_t>(product);
    new_hi += (lo << 24) + prime128_lower * hi;
    hi = new_hi;
    lo = new_lo;
    if (!xor_first) {
        lo ^= static_cast<std::uint64_t>(c);
    }
}

inline HashState fnv_new(int kind) { return hash_new(kind); }

inline HashState sha1_new() { return hash_new(hash_kind_sha1); }

inline HashState sha512_new(int kind) { return hash_new(kind); }

inline HashState adler32_new() { return hash_new(hash_kind_adler32); }

// the sha512 family works on 128 byte blocks; every other block based hash
// uses 64. crc and fnv update byte by byte and never reach this path.
inline bool hash_is_sha512_kind(int kind) {
    return kind == hash_kind_sha512 || kind == hash_kind_sha384
        || kind == hash_kind_sha512_224 || kind == hash_kind_sha512_256;
}

inline std::size_t hash_block_bytes(int kind) {
    return hash_is_sha512_kind(kind) ? 128 : 64;
}

inline void hash_compress_block(HashCore& c) {
    if (c.kind == hash_kind_md5) {
        md5_compress(c.md5_h, c.buf);
    } else if (c.kind == hash_kind_sha1) {
        sha1_compress(c.sha1_h, c.buf);
    } else if (hash_is_sha512_kind(c.kind)) {
        sha512_compress(c.sha512_h, c.buf);
    } else {
        sha256_compress(c.sha_h, c.buf);
    }
}

inline void hash_update(HashCore& c, const std::uint8_t* p, std::size_t n);

inline void hash_reset(HashState h) {
    hash_check(h);
    if (h.core->kind == hash_kind_hmac) {
        hash_reset_core(*h.core->hmac_inner);
        hash_reset_core(*h.core->hmac_outer);
        if (h.core->hmac_ipad != nullptr) {
            hash_update(*h.core->hmac_inner, h.core->hmac_ipad->data(),
                        h.core->hmac_ipad->size());
        }
        if (h.core->hmac_opad != nullptr) {
            hash_update(*h.core->hmac_outer, h.core->hmac_opad->data(),
                        h.core->hmac_opad->size());
        }
        return;
    }
    hash_reset_core(*h.core);
}

// ---------------------------------------------------------------- updates

inline std::uint32_t crc32_update(std::uint32_t crc, Crc32Table* tab,
                                  const Slice<std::uint8_t>& data) {
    crc32_table_check(tab);
    crc = ~crc;
    std::size_t i = 0;
    while (i < data.len) {
        crc = tab->t[(crc ^ data[i]) & 0xffu] ^ (crc >> 8);
        i += 1;
    }
    return ~crc;
}

inline std::uint32_t crc32_checksum(const Slice<std::uint8_t>& data,
                                    Crc32Table* tab) {
    return crc32_update(0, tab, data);
}

inline std::uint64_t crc64_update(std::uint64_t crc, Crc64Table* tab,
                                  const Slice<std::uint8_t>& data) {
    crc64_table_check(tab);
    crc = ~crc;
    std::size_t i = 0;
    while (i < data.len) {
        crc = tab->t[static_cast<std::size_t>((crc ^ data[i]) & 0xffu)]
            ^ (crc >> 8);
        i += 1;
    }
    return ~crc;
}

inline std::uint64_t crc64_checksum(const Slice<std::uint8_t>& data,
                                    Crc64Table* tab) {
    return crc64_update(0, tab, data);
}

inline void hash_update(HashCore& c, const std::uint8_t* p, std::size_t n) {
    if (c.kind == hash_kind_hmac) {
        hash_update(*c.hmac_inner, p, n);
        return;
    }
    if (hash_is_sha3_kind(c.kind)) {
        keccak_update(c, p, n);
        return;
    }
    if (c.kind == hash_kind_crc32) {
        Crc32Table* tab = c.crc_table;
        crc32_table_check(tab);
        std::size_t i = 0;
        while (i < n) {
            c.crc = tab->t[(c.crc ^ p[i]) & 0xffu] ^ (c.crc >> 8);
            i += 1;
        }
        c.total += n;
        return;
    }
    if (c.kind == hash_kind_crc64) {
        Crc64Table* tab = c.crc64_table;
        crc64_table_check(tab);
        std::size_t i = 0;
        while (i < n) {
            c.crc64 = tab->t[static_cast<std::size_t>(
                (c.crc64 ^ p[i]) & 0xffu)] ^ (c.crc64 >> 8);
            i += 1;
        }
        c.total += n;
        return;
    }
    if (c.kind == hash_kind_fnv32) {
        std::uint32_t h = static_cast<std::uint32_t>(c.fnv);
        std::size_t i = 0;
        while (i < n) {
            h = (h * 16777619u) ^ static_cast<std::uint32_t>(p[i]);
            i += 1;
        }
        c.fnv = h;
        c.total += n;
        return;
    }
    if (c.kind == hash_kind_fnv32a) {
        std::uint32_t h = static_cast<std::uint32_t>(c.fnv);
        std::size_t i = 0;
        while (i < n) {
            h = (h ^ static_cast<std::uint32_t>(p[i])) * 16777619u;
            i += 1;
        }
        c.fnv = h;
        c.total += n;
        return;
    }
    if (c.kind == hash_kind_fnv64) {
        std::uint64_t h = c.fnv;
        std::size_t i = 0;
        while (i < n) {
            h = (h * 1099511628211ull) ^ static_cast<std::uint64_t>(p[i]);
            i += 1;
        }
        c.fnv = h;
        c.total += n;
        return;
    }
    if (c.kind == hash_kind_fnv64a) {
        std::uint64_t h = c.fnv;
        std::size_t i = 0;
        while (i < n) {
            h = (h ^ static_cast<std::uint64_t>(p[i])) * 1099511628211ull;
            i += 1;
        }
        c.fnv = h;
        c.total += n;
        return;
    }
    if (c.kind == hash_kind_fnv128) {
        std::uint64_t hi = c.fnv_hi;
        std::uint64_t lo = c.fnv;
        std::size_t i = 0;
        while (i < n) {
            fnv128_step(hi, lo, p[i], false);
            i += 1;
        }
        c.fnv_hi = hi;
        c.fnv = lo;
        c.total += n;
        return;
    }
    if (c.kind == hash_kind_fnv128a) {
        std::uint64_t hi = c.fnv_hi;
        std::uint64_t lo = c.fnv;
        std::size_t i = 0;
        while (i < n) {
            fnv128_step(hi, lo, p[i], true);
            i += 1;
        }
        c.fnv_hi = hi;
        c.fnv = lo;
        c.total += n;
        return;
    }
    if (c.kind == hash_kind_adler32) {
        std::uint32_t a = c.adler_a;
        std::uint32_t b = c.adler_b;
        std::size_t i = 0;
        while (i < n) {
            a = (a + static_cast<std::uint32_t>(p[i])) % 65521u;
            b = (b + a) % 65521u;
            i += 1;
        }
        c.adler_a = a;
        c.adler_b = b;
        c.total += n;
        return;
    }
    c.total += n;
    const std::size_t block = hash_block_bytes(c.kind);
    std::size_t at = 0;
    while (at < n) {
        std::size_t take = block - c.buf_len;
        if (take > n - at) {
            take = n - at;
        }
        std::memcpy(c.buf + c.buf_len, p + at, take);
        c.buf_len += take;
        at += take;
        if (c.buf_len == block) {
            hash_compress_block(c);
            c.buf_len = 0;
        }
    }
}

inline std::tuple<std::int64_t, Error> hash_write(HashState h,
                                                  const Slice<std::uint8_t>& p) {
    hash_check(h);
    if (p.len > 0 && p.buf != nullptr) {
        hash_update(*h.core, p.buf->data() + p.off, p.len);
    }
    return std::make_tuple(static_cast<std::int64_t>(p.len), Error{});
}

// ---------------------------------------------------------------- digests

inline std::array<std::uint8_t, 16> md5_final(HashCore c) {
    const std::uint64_t bit_len = c.total * 8u;
    c.buf[c.buf_len] = 0x80;
    c.buf_len += 1;
    if (c.buf_len > 56) {
        while (c.buf_len < 64) {
            c.buf[c.buf_len] = 0;
            c.buf_len += 1;
        }
        md5_compress(c.md5_h, c.buf);
        c.buf_len = 0;
    }
    while (c.buf_len < 56) {
        c.buf[c.buf_len] = 0;
        c.buf_len += 1;
    }
    int i = 0;
    while (i < 8) {
        c.buf[56 + i] = static_cast<std::uint8_t>(
            (bit_len >> static_cast<unsigned>(i * 8)) & 0xffu);
        i += 1;
    }
    md5_compress(c.md5_h, c.buf);
    std::array<std::uint8_t, 16> out{};
    int j = 0;
    while (j < 4) {
        int b = 0;
        while (b < 4) {
            out[static_cast<std::size_t>(j) * 4
                + static_cast<std::size_t>(b)] = static_cast<std::uint8_t>(
                (c.md5_h[j] >> static_cast<unsigned>(b * 8)) & 0xffu);
            b += 1;
        }
        j += 1;
    }
    return out;
}

inline void sha_finalize(HashCore& c) {
    const std::uint64_t bit_len = c.total * 8u;
    c.buf[c.buf_len] = 0x80;
    c.buf_len += 1;
    if (c.buf_len > 56) {
        while (c.buf_len < 64) {
            c.buf[c.buf_len] = 0;
            c.buf_len += 1;
        }
        sha256_compress(c.sha_h, c.buf);
        c.buf_len = 0;
    }
    while (c.buf_len < 56) {
        c.buf[c.buf_len] = 0;
        c.buf_len += 1;
    }
    int i = 0;
    while (i < 8) {
        c.buf[56 + i] = static_cast<std::uint8_t>(
            (bit_len >> static_cast<unsigned>((7 - i) * 8)) & 0xffu);
        i += 1;
    }
    sha256_compress(c.sha_h, c.buf);
}

inline void sha1_finalize(HashCore& c) {
    const std::uint64_t bit_len = c.total * 8u;
    c.buf[c.buf_len] = 0x80;
    c.buf_len += 1;
    if (c.buf_len > 56) {
        while (c.buf_len < 64) {
            c.buf[c.buf_len] = 0;
            c.buf_len += 1;
        }
        sha1_compress(c.sha1_h, c.buf);
        c.buf_len = 0;
    }
    while (c.buf_len < 56) {
        c.buf[c.buf_len] = 0;
        c.buf_len += 1;
    }
    int i = 0;
    while (i < 8) {
        c.buf[56 + i] = static_cast<std::uint8_t>(
            (bit_len >> static_cast<unsigned>((7 - i) * 8)) & 0xffu);
        i += 1;
    }
    sha1_compress(c.sha1_h, c.buf);
}

// sha512 pads to 112 bytes, then writes a 16 byte big-endian bit count. the
// high half is always zero for the sizes this runtime can reach.
inline void sha512_finalize(HashCore& c) {
    const std::uint64_t bit_len = c.total * 8u;
    c.buf[c.buf_len] = 0x80;
    c.buf_len += 1;
    if (c.buf_len > 112) {
        while (c.buf_len < 128) {
            c.buf[c.buf_len] = 0;
            c.buf_len += 1;
        }
        sha512_compress(c.sha512_h, c.buf);
        c.buf_len = 0;
    }
    while (c.buf_len < 120) {
        c.buf[c.buf_len] = 0;
        c.buf_len += 1;
    }
    int i = 0;
    while (i < 8) {
        c.buf[120 + i] = static_cast<std::uint8_t>(
            (bit_len >> static_cast<unsigned>((7 - i) * 8)) & 0xffu);
        i += 1;
    }
    sha512_compress(c.sha512_h, c.buf);
}

inline void hash_push_be32(std::vector<std::uint8_t>& out,
                           std::uint32_t v) {
    out.push_back(static_cast<std::uint8_t>((v >> 24) & 0xffu));
    out.push_back(static_cast<std::uint8_t>((v >> 16) & 0xffu));
    out.push_back(static_cast<std::uint8_t>((v >> 8) & 0xffu));
    out.push_back(static_cast<std::uint8_t>(v & 0xffu));
}

inline void hash_push_be64(std::vector<std::uint8_t>& out,
                           std::uint64_t v) {
    int shift = 56;
    while (shift >= 0) {
        out.push_back(static_cast<std::uint8_t>(
            (v >> static_cast<unsigned>(shift)) & 0xffu));
        shift -= 8;
    }
}

inline void hash_digest_into(HashCore c, std::vector<std::uint8_t>& out) {
    if (c.kind == hash_kind_md5) {
        const std::array<std::uint8_t, 16> d = md5_final(c);
        out.insert(out.end(), d.begin(), d.end());
    } else if (c.kind == hash_kind_sha256 || c.kind == hash_kind_sha224) {
        sha_finalize(c);
        const int words = c.kind == hash_kind_sha224 ? 7 : 8;
        int j = 0;
        while (j < words) {
            out.push_back(static_cast<std::uint8_t>((c.sha_h[j] >> 24) & 0xffu));
            out.push_back(static_cast<std::uint8_t>((c.sha_h[j] >> 16) & 0xffu));
            out.push_back(static_cast<std::uint8_t>((c.sha_h[j] >> 8) & 0xffu));
            out.push_back(static_cast<std::uint8_t>(c.sha_h[j] & 0xffu));
            j += 1;
        }
    } else if (c.kind == hash_kind_sha1) {
        sha1_finalize(c);
        int j = 0;
        while (j < 5) {
            hash_push_be32(out, c.sha1_h[j]);
            j += 1;
        }
    } else if (hash_is_sha512_kind(c.kind)) {
        sha512_finalize(c);
        int words = 8;
        if (c.kind == hash_kind_sha384) {
            words = 6;
        } else if (c.kind == hash_kind_sha512_224) {
            // sha512/224 is 28 bytes, the first three and a half words.
            words = 4;
        } else if (c.kind == hash_kind_sha512_256) {
            words = 4;
        }
        const std::size_t before = out.size();
        int j = 0;
        while (j < words) {
            hash_push_be64(out, c.sha512_h[j]);
            j += 1;
        }
        if (c.kind == hash_kind_sha512_224) {
            out.resize(before + 28);
        }
    } else if (hash_is_sha3_kind(c.kind)) {
        keccak_finalize(c);
        keccak_squeeze_fixed(c, out);
    } else if (c.kind == hash_kind_adler32) {
        const std::uint32_t v = (c.adler_b << 16) | c.adler_a;
        hash_push_be32(out, v);
    } else if (c.kind == hash_kind_hmac) {
        // inner digest over ipad + message, then outer over opad + digest.
        HashCore inner = *c.hmac_inner;
        std::vector<std::uint8_t> idigest;
        hash_digest_into(inner, idigest);
        HashCore outer = *c.hmac_outer;
        if (!idigest.empty()) {
            hash_update(outer, idigest.data(), idigest.size());
        }
        hash_digest_into(outer, out);
    } else if (c.kind == hash_kind_crc64) {
        const std::uint64_t v = ~c.crc64;
        int shift = 56;
        while (shift >= 0) {
            out.push_back(static_cast<std::uint8_t>(
                (v >> static_cast<unsigned>(shift)) & 0xffu));
            shift -= 8;
        }
    } else if (c.kind == hash_kind_fnv32 || c.kind == hash_kind_fnv32a) {
        const std::uint32_t v = static_cast<std::uint32_t>(c.fnv);
        out.push_back(static_cast<std::uint8_t>((v >> 24) & 0xffu));
        out.push_back(static_cast<std::uint8_t>((v >> 16) & 0xffu));
        out.push_back(static_cast<std::uint8_t>((v >> 8) & 0xffu));
        out.push_back(static_cast<std::uint8_t>(v & 0xffu));
    } else if (c.kind == hash_kind_fnv64 || c.kind == hash_kind_fnv64a) {
        int shift = 56;
        while (shift >= 0) {
            out.push_back(static_cast<std::uint8_t>(
                (c.fnv >> static_cast<unsigned>(shift)) & 0xffu));
            shift -= 8;
        }
    } else if (c.kind == hash_kind_fnv128 || c.kind == hash_kind_fnv128a) {
        int shift = 56;
        while (shift >= 0) {
            out.push_back(static_cast<std::uint8_t>(
                (c.fnv_hi >> static_cast<unsigned>(shift)) & 0xffu));
            shift -= 8;
        }
        shift = 56;
        while (shift >= 0) {
            out.push_back(static_cast<std::uint8_t>(
                (c.fnv >> static_cast<unsigned>(shift)) & 0xffu));
            shift -= 8;
        }
    } else {
        const std::uint32_t v = ~c.crc;
        out.push_back(static_cast<std::uint8_t>((v >> 24) & 0xffu));
        out.push_back(static_cast<std::uint8_t>((v >> 16) & 0xffu));
        out.push_back(static_cast<std::uint8_t>((v >> 8) & 0xffu));
        out.push_back(static_cast<std::uint8_t>(v & 0xffu));
    }
}

inline Slice<std::uint8_t> hash_sum(HashState h,
                                    const Slice<std::uint8_t>& prefix) {
    hash_check(h);
    std::vector<std::uint8_t> out;
    out.reserve(prefix.len + 32);
    if (prefix.buf != nullptr) {
        std::size_t i = 0;
        while (i < prefix.len) {
            out.push_back(prefix[i]);
            i += 1;
        }
    }
    HashCore c = *h.core;
    hash_digest_into(c, out);
    auto buf = std::make_shared<std::vector<std::uint8_t>>(std::move(out));
    return Slice<std::uint8_t>(buf, 0, buf->size(), buf->size());
}

// hmac.New wraps one of the hash constructors. the key is hashed first when it
// is longer than the block size, then folded into the two pads.
inline std::int64_t hash_block_size(HashState h);

inline HashState hmac_new(int kind, const Slice<std::uint8_t>& key) {
    HashState base = hash_new(kind);
    const std::int64_t block = hash_block_size(base);
    std::vector<std::uint8_t> k;
    if (static_cast<std::int64_t>(key.len) > block) {
        HashState h = hash_new(kind);
        hash_write(h, key);
        Slice<std::uint8_t> d = hash_sum(h, Slice<std::uint8_t>());
        std::size_t i = 0;
        while (i < d.len) {
            k.push_back(d[i]);
            i += 1;
        }
    } else {
        std::size_t i = 0;
        while (i < key.len) {
            k.push_back(key[i]);
            i += 1;
        }
    }
    k.resize(static_cast<std::size_t>(block), 0);
    auto ipad = std::make_shared<std::vector<std::uint8_t>>(
        static_cast<std::size_t>(block));
    auto opad = std::make_shared<std::vector<std::uint8_t>>(
        static_cast<std::size_t>(block));
    std::size_t i = 0;
    while (i < static_cast<std::size_t>(block)) {
        (*ipad)[i] = static_cast<std::uint8_t>(k[i] ^ 0x36u);
        (*opad)[i] = static_cast<std::uint8_t>(k[i] ^ 0x5cu);
        i += 1;
    }
    auto core = std::make_shared<HashCore>();
    core->kind = hash_kind_hmac;
    core->hmac_inner = std::make_shared<HashCore>(*base.core);
    core->hmac_outer = std::make_shared<HashCore>(*base.core);
    core->hmac_ipad = ipad;
    core->hmac_opad = opad;
    core->hmac_block = static_cast<std::size_t>(block);
    hash_update(*core->hmac_inner, ipad->data(), ipad->size());
    hash_update(*core->hmac_outer, opad->data(), opad->size());
    HashState out;
    out.core = core;
    return out;
}

inline bool hmac_equal(const Slice<std::uint8_t>& a,
                       const Slice<std::uint8_t>& b) {
    if (a.len != b.len) {
        return false;
    }
    std::uint8_t diff = 0;
    std::size_t i = 0;
    while (i < a.len) {
        diff = static_cast<std::uint8_t>(diff | (a[i] ^ b[i]));
        i += 1;
    }
    return diff == 0;
}

inline std::int64_t hash_size(HashState h) {
    hash_check(h);
    if (h.core->kind == hash_kind_hmac) {
        HashState inner;
        inner.core = h.core->hmac_inner;
        return hash_size(inner);
    }
    if (h.core->kind == hash_kind_md5) {
        return 16;
    }
    if (h.core->kind == hash_kind_sha224) {
        return 28;
    }
    if (h.core->kind == hash_kind_sha256) {
        return 32;
    }
    if (h.core->kind == hash_kind_sha1) {
        return 20;
    }
    if (h.core->kind == hash_kind_sha512) {
        return 64;
    }
    if (h.core->kind == hash_kind_sha384) {
        return 48;
    }
    if (h.core->kind == hash_kind_sha512_224) {
        return 28;
    }
    if (h.core->kind == hash_kind_sha512_256) {
        return 32;
    }
    if (h.core->kind == hash_kind_sha3_224) {
        return 28;
    }
    if (h.core->kind == hash_kind_sha3_256) {
        return 32;
    }
    if (h.core->kind == hash_kind_sha3_384) {
        return 48;
    }
    if (h.core->kind == hash_kind_sha3_512) {
        return 64;
    }
    if (h.core->kind == hash_kind_crc64 || h.core->kind == hash_kind_fnv64
        || h.core->kind == hash_kind_fnv64a) {
        return 8;
    }
    if (h.core->kind == hash_kind_fnv128
        || h.core->kind == hash_kind_fnv128a) {
        return 16;
    }
    return 4;
}

// the 32 and 64 bit hashes also expose the digest as an integer.
inline std::uint32_t hash_sum32(HashState h) {
    hash_check(h);
    if (h.core->kind == hash_kind_crc32) {
        return ~h.core->crc;
    }
    if (h.core->kind == hash_kind_fnv32 || h.core->kind == hash_kind_fnv32a) {
        return static_cast<std::uint32_t>(h.core->fnv);
    }
    if (h.core->kind == hash_kind_adler32) {
        return (h.core->adler_b << 16) | h.core->adler_a;
    }
    panic(std::string("runtime error: Sum32 on a non 32-bit hash"));
}

inline std::uint64_t hash_sum64(HashState h) {
    hash_check(h);
    if (h.core->kind == hash_kind_crc64) {
        return ~h.core->crc64;
    }
    if (h.core->kind == hash_kind_fnv64 || h.core->kind == hash_kind_fnv64a) {
        return h.core->fnv;
    }
    panic(std::string("runtime error: Sum64 on a non 64-bit hash"));
}

inline std::int64_t hash_block_size(HashState h) {
    hash_check(h);
    if (h.core->kind == hash_kind_hmac) {
        return static_cast<std::int64_t>(h.core->hmac_block);
    }
    if (h.core->kind == hash_kind_adler32) {
        return 4;
    }
    if (h.core->kind == hash_kind_crc32 || h.core->kind == hash_kind_crc64
        || h.core->kind == hash_kind_fnv32
        || h.core->kind == hash_kind_fnv32a
        || h.core->kind == hash_kind_fnv64
        || h.core->kind == hash_kind_fnv64a
        || h.core->kind == hash_kind_fnv128
        || h.core->kind == hash_kind_fnv128a) {
        return 1;
    }
    if (hash_is_sha512_kind(h.core->kind)) {
        return 128;
    }
    if (hash_is_sha3_kind(h.core->kind)) {
        return static_cast<std::int64_t>(h.core->keccak_rate);
    }
    return 64;
}

// one-shot sha224 helper for the package function.
inline std::array<std::uint8_t, 28> sha256_sum224(const Slice<std::uint8_t>& data) {
    HashState h = sha256_new(true);
    if (data.len > 0 && data.buf != nullptr) {
        hash_update(*h.core, data.buf->data() + data.off, data.len);
    }
    HashCore c = *h.core;
    sha_finalize(c);
    std::array<std::uint8_t, 28> out{};
    int j = 0;
    while (j < 7) {
        out[static_cast<std::size_t>(j) * 4] =
            static_cast<std::uint8_t>((c.sha_h[j] >> 24) & 0xffu);
        out[static_cast<std::size_t>(j) * 4 + 1] =
            static_cast<std::uint8_t>((c.sha_h[j] >> 16) & 0xffu);
        out[static_cast<std::size_t>(j) * 4 + 2] =
            static_cast<std::uint8_t>((c.sha_h[j] >> 8) & 0xffu);
        out[static_cast<std::size_t>(j) * 4 + 3] =
            static_cast<std::uint8_t>(c.sha_h[j] & 0xffu);
        j += 1;
    }
    return out;
}

// one-shot helpers for the package level Sum functions. they run the same
// streaming core so a one-shot digest always agrees with New().Write().Sum().
inline std::array<std::uint8_t, 20> sha1_sum(const Slice<std::uint8_t>& data) {
    HashState h = sha1_new();
    if (data.len > 0 && data.buf != nullptr) {
        hash_update(*h.core, data.buf->data() + data.off, data.len);
    }
    HashCore c = *h.core;
    sha1_finalize(c);
    std::array<std::uint8_t, 20> out{};
    int j = 0;
    while (j < 5) {
        out[static_cast<std::size_t>(j) * 4] =
            static_cast<std::uint8_t>((c.sha1_h[j] >> 24) & 0xffu);
        out[static_cast<std::size_t>(j) * 4 + 1] =
            static_cast<std::uint8_t>((c.sha1_h[j] >> 16) & 0xffu);
        out[static_cast<std::size_t>(j) * 4 + 2] =
            static_cast<std::uint8_t>((c.sha1_h[j] >> 8) & 0xffu);
        out[static_cast<std::size_t>(j) * 4 + 3] =
            static_cast<std::uint8_t>(c.sha1_h[j] & 0xffu);
        j += 1;
    }
    return out;
}

// returns the first `words` big-endian words of the sha512 family digest,
// which is how the truncated variants are defined.
inline std::vector<std::uint8_t> sha512_sum_words(
    const Slice<std::uint8_t>& data, int kind, int words) {
    HashState h = sha512_new(kind);
    if (data.len > 0 && data.buf != nullptr) {
        hash_update(*h.core, data.buf->data() + data.off, data.len);
    }
    HashCore c = *h.core;
    sha512_finalize(c);
    std::vector<std::uint8_t> out;
    out.reserve(static_cast<std::size_t>(words) * 8);
    int j = 0;
    while (j < words) {
        hash_push_be64(out, c.sha512_h[j]);
        j += 1;
    }
    return out;
}

inline std::array<std::uint8_t, 64> sha512_sum512(
    const Slice<std::uint8_t>& data) {
    const std::vector<std::uint8_t> v = sha512_sum_words(
        data, hash_kind_sha512, 8);
    std::array<std::uint8_t, 64> out{};
    std::size_t i = 0;
    while (i < out.size()) {
        out[i] = v[i];
        i += 1;
    }
    return out;
}

inline std::array<std::uint8_t, 48> sha512_sum384(
    const Slice<std::uint8_t>& data) {
    const std::vector<std::uint8_t> v = sha512_sum_words(
        data, hash_kind_sha384, 6);
    std::array<std::uint8_t, 48> out{};
    std::size_t i = 0;
    while (i < out.size()) {
        out[i] = v[i];
        i += 1;
    }
    return out;
}

inline std::array<std::uint8_t, 28> sha512_sum224(
    const Slice<std::uint8_t>& data) {
    const std::vector<std::uint8_t> v = sha512_sum_words(
        data, hash_kind_sha512_224, 4);
    std::array<std::uint8_t, 28> out{};
    std::size_t i = 0;
    while (i < out.size()) {
        out[i] = v[i];
        i += 1;
    }
    return out;
}

inline std::array<std::uint8_t, 32> sha512_sum256(
    const Slice<std::uint8_t>& data) {
    const std::vector<std::uint8_t> v = sha512_sum_words(
        data, hash_kind_sha512_256, 4);
    std::array<std::uint8_t, 32> out{};
    std::size_t i = 0;
    while (i < out.size()) {
        out[i] = v[i];
        i += 1;
    }
    return out;
}

// -------------------------------------------------------------------- sha3

inline HashState sha3_new(int kind) { return hash_new(kind); }
inline HashState sha3_new224() { return hash_new(hash_kind_sha3_224); }
inline HashState sha3_new256() { return hash_new(hash_kind_sha3_256); }
inline HashState sha3_new384() { return hash_new(hash_kind_sha3_384); }
inline HashState sha3_new512() { return hash_new(hash_kind_sha3_512); }

inline std::vector<std::uint8_t> sha3_sum_words(const Slice<std::uint8_t>& data,
                                                int kind, std::size_t out_len) {
    HashState h = sha3_new(kind);
    if (data.len > 0 && data.buf != nullptr) {
        hash_update(*h.core, data.buf->data() + data.off, data.len);
    }
    std::vector<std::uint8_t> out;
    hash_digest_into(*h.core, out);
    out.resize(out_len);
    return out;
}

inline std::array<std::uint8_t, 28> sha3_sum224(const Slice<std::uint8_t>& data) {
    const std::vector<std::uint8_t> v = sha3_sum_words(data, hash_kind_sha3_224, 28);
    std::array<std::uint8_t, 28> out{};
    for (std::size_t i = 0; i < out.size(); ++i) out[i] = v[i];
    return out;
}

inline std::array<std::uint8_t, 32> sha3_sum256(const Slice<std::uint8_t>& data) {
    const std::vector<std::uint8_t> v = sha3_sum_words(data, hash_kind_sha3_256, 32);
    std::array<std::uint8_t, 32> out{};
    for (std::size_t i = 0; i < out.size(); ++i) out[i] = v[i];
    return out;
}

inline std::array<std::uint8_t, 48> sha3_sum384(const Slice<std::uint8_t>& data) {
    const std::vector<std::uint8_t> v = sha3_sum_words(data, hash_kind_sha3_384, 48);
    std::array<std::uint8_t, 48> out{};
    for (std::size_t i = 0; i < out.size(); ++i) out[i] = v[i];
    return out;
}



struct GoShake {
    std::uint64_t keccak[25] = {};
    std::uint8_t buf[200] = {};
    std::size_t buf_len = 0;
    std::size_t rate = 168;
    bool squeezing = false;
    std::uint8_t squeeze_block[200] = {};
    std::size_t squeeze_off = 0;
    std::size_t squeeze_avail = 0; // bytes available in current block
};

inline void shake_init(GoShake& s, int kind) {
    std::memset(s.keccak, 0, sizeof(s.keccak));
    std::memset(s.buf, 0, sizeof(s.buf));
    s.buf_len = 0;
    s.rate = (kind == 128) ? 168 : 136;
    s.squeezing = false;
    s.squeeze_off = 0;
    s.squeeze_avail = 0;
}

inline GoShake* shake_new(int kind) {
    GoShake* s = new GoShake();
    shake_init(*s, kind);
    return s;
}

inline GoShake* shake_new128() { return shake_new(128); }
inline GoShake* shake_new256() { return shake_new(256); }

inline void shake_reset(GoShake* s) {
    if (s == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil pointer dereference"));
    }
    const std::size_t rate = s->rate;
    shake_init(*s, rate == 168 ? 128 : 256);
}

inline void shake_absorb_block(GoShake& s, const std::uint8_t* p) {
    std::size_t lanes = s.rate / 8;
    for (std::size_t i = 0; i < lanes; ++i) {
        std::uint64_t w = 0;
        for (std::size_t b = 0; b < 8; ++b) {
            w |= static_cast<std::uint64_t>(p[i * 8 + b]) << (8 * b);
        }
        s.keccak[i] ^= w;
    }
    keccak_f1600(s.keccak);
}

inline std::tuple<std::int64_t, Error> shake_write(GoShake* s, const Slice<std::uint8_t>& p) {
    if (s == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil pointer dereference"));
    }
    if (s->squeezing) {
        panic(std::string("sha3: Write after Read"));
    }
    const std::uint8_t* data = (p.len == 0 || p.buf == nullptr) ? nullptr : (p.buf->data() + p.off);
    std::size_t n = p.len;
    std::size_t at = 0;
    if (s->buf_len > 0) {
        std::size_t take = s->rate - s->buf_len;
        if (take > n) take = n;
        if (take > 0 && data != nullptr) std::memcpy(s->buf + s->buf_len, data, take);
        s->buf_len += take;
        at += take;
        if (s->buf_len == s->rate) {
            shake_absorb_block(*s, s->buf);
            s->buf_len = 0;
        }
    }
    while (at + s->rate <= n) {
        shake_absorb_block(*s, data + at);
        at += s->rate;
    }
    if (at < n) {
        std::size_t rem = n - at;
        if (data != nullptr) std::memcpy(s->buf, data + at, rem);
        s->buf_len = rem;
    }
    return std::make_tuple(static_cast<std::int64_t>(p.len), Error{});
}

inline void shake_finalize(GoShake& s) {
    std::uint8_t pad[200] = {};
    if (s.buf_len > 0) std::memcpy(pad, s.buf, s.buf_len);
    pad[s.buf_len] ^= 0x1f;
    pad[s.rate - 1] ^= 0x80;
    shake_absorb_block(s, pad);
    s.buf_len = 0;
    s.squeezing = true;
    s.squeeze_off = 0;
    s.squeeze_avail = 0;
}

inline void shake_fill_block(GoShake& s) {
    std::size_t lanes = s.rate / 8;
    for (std::size_t i = 0; i < lanes; ++i) {
        std::uint64_t w = s.keccak[i];
        for (std::size_t b = 0; b < 8; ++b) {
            s.squeeze_block[i * 8 + b] = static_cast<std::uint8_t>((w >> (8 * b)) & 0xffu);
        }
    }
    s.squeeze_off = 0;
    s.squeeze_avail = s.rate;
}

inline std::tuple<std::int64_t, Error> shake_read(GoShake* s, const Slice<std::uint8_t>& p) {
    if (s == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil pointer dereference"));
    }
    if (!s->squeezing) {
        shake_finalize(*s);
    }
    if (p.len == 0) return std::make_tuple(std::int64_t(0), Error{});
    std::uint8_t* dst = (p.buf == nullptr) ? nullptr : (p.buf->data() + p.off);
    std::size_t want = p.len;
    std::size_t done = 0;
    while (done < want) {
        if (s->squeeze_off >= s->squeeze_avail) {
            if (s->squeeze_avail != 0) {
                // after consuming a full block, permute for next
                keccak_f1600(s->keccak);
            }
            shake_fill_block(*s);
        }
        std::size_t take = s->squeeze_avail - s->squeeze_off;
        if (take > want - done) take = want - done;
        if (dst != nullptr) {
            std::memcpy(dst + done, s->squeeze_block + s->squeeze_off, take);
        }
        s->squeeze_off += take;
        done += take;
    }
    return std::make_tuple(static_cast<std::int64_t>(done), Error{});
}

inline int shake_block_size(GoShake* s) {
    if (s == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil pointer dereference"));
    }
    return static_cast<int>(s->rate);
}

inline void write_value(std::ostream& out, GoShake*) { out << "&{}"; }

inline Slice<std::uint8_t> sha3_sum_shake(const Slice<std::uint8_t>& data,
                                          int shake_kind, std::int64_t len) {
    if (len < 0) {
        panic(std::string("negative length"));
    }
    HashCore c;
    c.kind = shake_kind;
    c.total = 0;
    c.buf_len = 0;
    for (int i = 0; i < 25; ++i) c.keccak[i] = 0;
    if (shake_kind == 128) {
        c.keccak_rate = 168;
    } else {
        c.keccak_rate = 136;
    }
    c.keccak_out = 0;
    if (data.len > 0 && data.buf != nullptr) {
        keccak_update(c, data.buf->data() + data.off, data.len);
    }
    keccak_finalize_domain(c, 0x1f);
    std::vector<std::uint8_t> out;
    out.reserve(static_cast<std::size_t>(len));
    keccak_squeeze_n(c, out, static_cast<std::size_t>(len));
    auto buf = std::make_shared<std::vector<std::uint8_t>>(std::move(out));
    return Slice<std::uint8_t>(buf, 0, buf->size(), buf->size());
}

inline Slice<std::uint8_t> sha3_sum_shake128(const Slice<std::uint8_t>& data,
                                             std::int64_t len) {
    return sha3_sum_shake(data, 128, len);
}

inline Slice<std::uint8_t> sha3_sum_shake256(const Slice<std::uint8_t>& data,
                                             std::int64_t len) {
    return sha3_sum_shake(data, 256, len);
}

inline std::array<std::uint8_t, 64> sha3_sum512(const Slice<std::uint8_t>& data) {
    const std::vector<std::uint8_t> v = sha3_sum_words(data, hash_kind_sha3_512, 64);
    std::array<std::uint8_t, 64> out{};
    for (std::size_t i = 0; i < out.size(); ++i) out[i] = v[i];
    return out;
}

inline std::uint32_t adler32_checksum(const Slice<std::uint8_t>& data) {
    HashState h = adler32_new();
    if (data.len > 0 && data.buf != nullptr) {
        hash_update(*h.core, data.buf->data() + data.off, data.len);
    }
    return (h.core->adler_b << 16) | h.core->adler_a;
}

inline void write_value(std::ostream& out, const HashState&) {
    out << "{}";
}

inline void write_value(std::ostream& out, const Crc32Table&) {
    out << "{}";
}

inline void write_value(std::ostream& out, const Crc64Table&) {
    out << "{}";
}

// crypto/rand.Read fills the buffer from the kernel's entropy source. a
// successful call always fills the whole slice, matching Go's contract.
inline std::tuple<std::int64_t, Error> crypto_rand_read(
    const Slice<std::uint8_t>& b) {
    if (b.len == 0 || b.buf == nullptr) {
        return std::make_tuple(std::int64_t(0), Error{});
    }
    static int fd = -1;
    static std::once_flag open_once;
    std::call_once(open_once, []() {
        fd = ::open("/dev/urandom", O_RDONLY | O_CLOEXEC);
    });
    if (fd < 0) {
        return std::make_tuple(std::int64_t(0),
            new_sys_error("crypto/rand: " + os_reason(errno), errno));
    }
    std::size_t off = 0;
    while (off < b.len) {
        ssize_t n = ::read(fd, b.buf->data() + b.off + off, b.len - off);
        if (n > 0) {
            off += static_cast<std::size_t>(n);
        } else if (n < 0 && errno == EINTR) {
            continue;
        } else {
            return std::make_tuple(static_cast<std::int64_t>(off),
                new_sys_error("crypto/rand: " + os_reason(errno), errno));
        }
    }
    return std::make_tuple(static_cast<std::int64_t>(b.len), Error{});
}

} // namespace gocpp

#endif // GOCPP_STD_HASH_HASH_HPP
