// streaming hash support for c++ emitted by the go to c++ compiler.
//
// go's crypto packages expose their state through the hash.Hash interface.
// the subset has no interface values here, so hash.Hash is modelled as a small
// copyable record holding a shared core. copies share the same core, exactly
// like copying an interface value shares the concrete state behind it.
//
// md5 and sha256 are implemented with the fips 180-4 and rfc 1321 compression
// functions, and crc32 with go's reflected table loop, so the digests match go
// without any external crypto library.

#pragma once

#include <array>
#include <cstdint>
#include <cstring>
#include <memory>
#include <tuple>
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
};

struct HashCore {
    int kind = hash_kind_md5;
    std::uint32_t md5_h[4] = {0x67452301u, 0xefcdab89u, 0x98badcfeu,
                              0x10325476u};
    std::uint32_t sha_h[8] = {0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u,
                              0xa54ff53au, 0x510e527fu, 0x9b05688cu,
                              0x1f83d9abu, 0x5be0cd19u};
    std::uint32_t crc = 0xffffffffu;
    Crc32Table* crc_table = nullptr;
    std::uint64_t crc64 = 0xffffffffffffffffull;
    Crc64Table* crc64_table = nullptr;
    // fnv keeps a 32 or 64 bit word in fnv, and the two 64 bit halves of the
    // 128 bit variants in fnv_hi/fnv.
    std::uint64_t fnv = 0;
    std::uint64_t fnv_hi = 0;
    std::uint64_t total = 0;
    std::uint8_t buf[64] = {};
    std::size_t buf_len = 0;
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
    } else if (c.kind == hash_kind_fnv32 || c.kind == hash_kind_fnv32a) {
        c.fnv = 2166136261u;
    } else if (c.kind == hash_kind_fnv64 || c.kind == hash_kind_fnv64a) {
        c.fnv = 14695981039346656037ull;
    } else if (c.kind == hash_kind_fnv128 || c.kind == hash_kind_fnv128a) {
        c.fnv_hi = 0x6c62272e07bb0142ull;
        c.fnv = 0x62b821756295c58dull;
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

inline void hash_reset(HashState h) {
    hash_check(h);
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
    c.total += n;
    std::size_t at = 0;
    while (at < n) {
        std::size_t take = 64 - c.buf_len;
        if (take > n - at) {
            take = n - at;
        }
        std::memcpy(c.buf + c.buf_len, p + at, take);
        c.buf_len += take;
        at += take;
        if (c.buf_len == 64) {
            if (c.kind == hash_kind_md5) {
                md5_compress(c.md5_h, c.buf);
            } else {
                sha256_compress(c.sha_h, c.buf);
            }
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
    auto buf = std::make_shared<std::vector<std::uint8_t>>(std::move(out));
    return Slice<std::uint8_t>(buf, 0, buf->size(), buf->size());
}

inline std::int64_t hash_size(HashState h) {
    hash_check(h);
    if (h.core->kind == hash_kind_md5) {
        return 16;
    }
    if (h.core->kind == hash_kind_sha224) {
        return 28;
    }
    if (h.core->kind == hash_kind_sha256) {
        return 32;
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
    if (h.core->kind == hash_kind_crc32 || h.core->kind == hash_kind_crc64
        || h.core->kind == hash_kind_fnv32
        || h.core->kind == hash_kind_fnv32a
        || h.core->kind == hash_kind_fnv64
        || h.core->kind == hash_kind_fnv64a
        || h.core->kind == hash_kind_fnv128
        || h.core->kind == hash_kind_fnv128a) {
        return 1;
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

inline void write_value(std::ostream& out, const HashState&) {
    out << "{}";
}

inline void write_value(std::ostream& out, const Crc32Table&) {
    out << "{}";
}

inline void write_value(std::ostream& out, const Crc64Table&) {
    out << "{}";
}

} // namespace gocpp
