#ifndef GOCPP_STD_MATH_RAND_V2_V2_HPP
#define GOCPP_STD_MATH_RAND_V2_V2_HPP

// math/rand/v2 for c++ emitted by the go to c++ compiler.
//
// this is a direct port of go's math/rand/v2: the PCG-DXSM source, the
// ChaCha8 source (including the generic block function and its four way
// interleaving), the Lemire multiply-shift bounded generator, and the
// ziggurat normal and exponential samplers. the ziggurat tables are shared
// with the math/rand port because they hold the same numbers.
//
// a Rand is a source behind an interface in go. the subset models the two
// concrete sources the package ships, so a Rand keeps a pointer plus a small
// kind tag instead of a virtual class.


#include <array>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string>
#include <tuple>

namespace gocpp {

// ------------------------------------------------------------------- pcg

// a PCG is go's 128 bit PCG-DXSM generator. a zero PCG is NewPCG(0, 0).
struct RandV2PCG {
    std::uint64_t hi = 0;
    std::uint64_t lo = 0;
};

inline void rand_v2_pcg_require(const RandV2PCG* p) {
    if (p == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
}

inline RandV2PCG* rand_v2_new_pcg(std::uint64_t seed1, std::uint64_t seed2) {
    RandV2PCG* p = new RandV2PCG();
    p->hi = seed1;
    p->lo = seed2;
    return p;
}

inline void rand_v2_pcg_seed(RandV2PCG* p, std::uint64_t seed1,
                             std::uint64_t seed2) {
    rand_v2_pcg_require(p);
    p->hi = seed1;
    p->lo = seed2;
}

// rand_v2_pcg_next advances the 128 bit state: state = state*mul + inc, and
// returns the new high and low halves.
inline void rand_v2_pcg_next(RandV2PCG* p, std::uint64_t* out_hi,
                             std::uint64_t* out_lo) {
    constexpr std::uint64_t mul_hi = 2549297995355413924ULL;
    constexpr std::uint64_t mul_lo = 4865540595714422341ULL;
    constexpr std::uint64_t inc_hi = 6364136223846793005ULL;
    constexpr std::uint64_t inc_lo = 1442695040888963407ULL;
    const unsigned __int128 prod =
        static_cast<unsigned __int128>(p->lo) * mul_lo;
    std::uint64_t hi = static_cast<std::uint64_t>(prod >> 64);
    std::uint64_t lo = static_cast<std::uint64_t>(prod);
    hi += p->hi * mul_lo + p->lo * mul_hi;
    const std::uint64_t next_lo = lo + inc_lo;
    const std::uint64_t carry = next_lo < lo ? 1 : 0;
    hi += inc_hi + carry;
    p->lo = next_lo;
    p->hi = hi;
    *out_hi = hi;
    *out_lo = next_lo;
}

inline std::uint64_t rand_v2_pcg_uint64(RandV2PCG* p) {
    rand_v2_pcg_require(p);
    std::uint64_t hi = 0;
    std::uint64_t lo = 0;
    rand_v2_pcg_next(p, &hi, &lo);
    // DXSM "double xorshift multiply".
    constexpr std::uint64_t cheap_mul = 0xda942042e4dd58b5ULL;
    hi ^= hi >> 32;
    hi *= cheap_mul;
    hi ^= hi >> 48;
    hi *= (lo | 1);
    return hi;
}

// ---------------------------------------------------------------- chacha8

// a ChaCha8 is go's ChaCha8 source: four ChaCha blocks computed together with
// the same interleaving the assembly uses, plus the eight byte Read remainder.
struct RandV2ChaCha8 {
    std::uint64_t buf[32]{};
    std::uint64_t seed[4]{};
    std::uint32_t i = 0;
    std::uint32_t n = 0;
    std::uint32_t c = 0;
    std::uint8_t read_buf[8]{};
    std::int64_t read_len = 0;
};

inline std::uint32_t rand_v2_rotl(std::uint32_t x, int n) {
    return static_cast<std::uint32_t>((x << n) | (x >> (32 - n)));
}

inline void rand_v2_qr(std::uint32_t& a, std::uint32_t& b, std::uint32_t& c,
                       std::uint32_t& d) {
    a += b;
    d ^= a;
    d = rand_v2_rotl(d, 16);
    c += d;
    b ^= c;
    b = rand_v2_rotl(b, 12);
    a += b;
    d ^= a;
    d = rand_v2_rotl(d, 8);
    c += d;
    b ^= c;
    b = rand_v2_rotl(b, 7);
}

// rand_v2_chacha8_block is the generic block function from go's
// internal/chacha8rand. it fills buf with four interleaved ChaCha8 blocks.
inline void rand_v2_chacha8_block(const std::uint64_t seed[4],
                                  std::uint64_t buf[32],
                                  std::uint32_t counter) {
    std::uint32_t b[16][4];
    int col = 0;
    while (col < 4) {
        b[0][col] = 0x61707865;
        b[1][col] = 0x3320646e;
        b[2][col] = 0x79622d32;
        b[3][col] = 0x6b206574;
        b[4][col] = static_cast<std::uint32_t>(seed[0]);
        b[5][col] = static_cast<std::uint32_t>(seed[0] >> 32);
        b[6][col] = static_cast<std::uint32_t>(seed[1]);
        b[7][col] = static_cast<std::uint32_t>(seed[1] >> 32);
        b[8][col] = static_cast<std::uint32_t>(seed[2]);
        b[9][col] = static_cast<std::uint32_t>(seed[2] >> 32);
        b[10][col] = static_cast<std::uint32_t>(seed[3]);
        b[11][col] = static_cast<std::uint32_t>(seed[3] >> 32);
        b[12][col] = counter + static_cast<std::uint32_t>(col);
        b[13][col] = 0;
        b[14][col] = 0;
        b[15][col] = 0;
        col += 1;
    }
    col = 0;
    while (col < 4) {
        std::uint32_t b0 = b[0][col];
        std::uint32_t b1 = b[1][col];
        std::uint32_t b2 = b[2][col];
        std::uint32_t b3 = b[3][col];
        std::uint32_t b4 = b[4][col];
        std::uint32_t b5 = b[5][col];
        std::uint32_t b6 = b[6][col];
        std::uint32_t b7 = b[7][col];
        std::uint32_t b8 = b[8][col];
        std::uint32_t b9 = b[9][col];
        std::uint32_t b10 = b[10][col];
        std::uint32_t b11 = b[11][col];
        std::uint32_t b12 = b[12][col];
        std::uint32_t b13 = b[13][col];
        std::uint32_t b14 = b[14][col];
        std::uint32_t b15 = b[15][col];
        int round = 0;
        while (round < 4) {
            rand_v2_qr(b0, b4, b8, b12);
            rand_v2_qr(b1, b5, b9, b13);
            rand_v2_qr(b2, b6, b10, b14);
            rand_v2_qr(b3, b7, b11, b15);
            rand_v2_qr(b0, b5, b10, b15);
            rand_v2_qr(b1, b6, b11, b12);
            rand_v2_qr(b2, b7, b8, b13);
            rand_v2_qr(b3, b4, b9, b14);
            round += 1;
        }
        b[0][col] = b0;
        b[1][col] = b1;
        b[2][col] = b2;
        b[3][col] = b3;
        b[4][col] += b4;
        b[5][col] += b5;
        b[6][col] += b6;
        b[7][col] += b7;
        b[8][col] += b8;
        b[9][col] += b9;
        b[10][col] += b10;
        b[11][col] += b11;
        b[12][col] = b12;
        b[13][col] = b13;
        b[14][col] = b14;
        b[15][col] = b15;
        col += 1;
    }
    int k = 0;
    while (k < 16) {
        buf[2 * k] = static_cast<std::uint64_t>(b[k][0])
            | (static_cast<std::uint64_t>(b[k][1]) << 32);
        buf[2 * k + 1] = static_cast<std::uint64_t>(b[k][2])
            | (static_cast<std::uint64_t>(b[k][3]) << 32);
        k += 1;
    }
}

inline void rand_v2_chacha8_require(const RandV2ChaCha8* c) {
    if (c == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
}

inline std::uint64_t rand_v2_le64(const std::uint8_t* p) {
    std::uint64_t v = 0;
    int i = 0;
    while (i < 8) {
        v |= static_cast<std::uint64_t>(p[i]) << (8 * i);
        i += 1;
    }
    return v;
}

inline void rand_v2_chacha8_init64(RandV2ChaCha8* c,
                                   const std::uint64_t seed[4]) {
    int i = 0;
    while (i < 4) {
        c->seed[i] = seed[i];
        i += 1;
    }
    rand_v2_chacha8_block(c->seed, c->buf, 0);
    c->c = 0;
    c->i = 0;
    c->n = 32;
}

inline void rand_v2_chacha8_seed(RandV2ChaCha8* c,
                                 const std::array<std::uint8_t, 32>& seed) {
    rand_v2_chacha8_require(c);
    std::uint64_t words[4];
    int i = 0;
    while (i < 4) {
        words[i] = rand_v2_le64(seed.data() + 8 * i);
        i += 1;
    }
    rand_v2_chacha8_init64(c, words);
    c->read_len = 0;
    i = 0;
    while (i < 8) {
        c->read_buf[i] = 0;
        i += 1;
    }
}

inline RandV2ChaCha8* rand_v2_new_chacha8(
    const std::array<std::uint8_t, 32>& seed) {
    RandV2ChaCha8* c = new RandV2ChaCha8();
    rand_v2_chacha8_seed(c, seed);
    return c;
}

inline bool rand_v2_chacha8_next(RandV2ChaCha8* c, std::uint64_t* out) {
    if (c->i >= c->n) {
        return false;
    }
    const std::uint32_t i = c->i;
    c->i = i + 1;
    *out = c->buf[i & 31];
    return true;
}

inline void rand_v2_chacha8_refill(RandV2ChaCha8* c) {
    c->c += 4;
    if (c->c == 16) {
        // reseed with the last four generated words for forward secrecy.
        c->seed[0] = c->buf[32 - 4 + 0];
        c->seed[1] = c->buf[32 - 4 + 1];
        c->seed[2] = c->buf[32 - 4 + 2];
        c->seed[3] = c->buf[32 - 4 + 3];
        c->c = 0;
    }
    rand_v2_chacha8_block(c->seed, c->buf, c->c);
    c->i = 0;
    c->n = 32;
    if (c->c == 12) {
        c->n = 32 - 4;
    }
}

inline std::uint64_t rand_v2_chacha8_uint64(RandV2ChaCha8* c) {
    rand_v2_chacha8_require(c);
    while (true) {
        std::uint64_t x = 0;
        if (rand_v2_chacha8_next(c, &x)) {
            return x;
        }
        rand_v2_chacha8_refill(c);
    }
}

inline std::tuple<std::int64_t, Error> rand_v2_chacha8_read(
    RandV2ChaCha8* c, Slice<std::uint8_t> p) {
    rand_v2_chacha8_require(c);
    const std::int64_t total = static_cast<std::int64_t>(p.len);
    std::int64_t off = 0;
    if (c->read_len > 0) {
        std::int64_t take = c->read_len;
        if (take > total) {
            take = total;
        }
        const std::int64_t start = 8 - c->read_len;
        std::int64_t j = 0;
        while (j < take) {
            p[off + j] = c->read_buf[start + j];
            j += 1;
        }
        c->read_len -= take;
        off += take;
    }
    while (total - off >= 8) {
        const std::uint64_t v = rand_v2_chacha8_uint64(c);
        std::int64_t j = 0;
        while (j < 8) {
            p[off + j] = static_cast<std::uint8_t>(v >> (8 * j));
            j += 1;
        }
        off += 8;
    }
    if (total - off > 0) {
        const std::uint64_t v = rand_v2_chacha8_uint64(c);
        std::int64_t j = 0;
        while (j < 8) {
            c->read_buf[j] = static_cast<std::uint8_t>(v >> (8 * j));
            j += 1;
        }
        const std::int64_t take = total - off;
        j = 0;
        while (j < take) {
            p[off + j] = c->read_buf[j];
            j += 1;
        }
        c->read_len = 8 - take;
    }
    return std::make_tuple(total, Error{});
}

// ------------------------------------------------------------------- rand

// a Rand is go's *rand.Rand: a source behind an interface. the source may be
// a PCG or a ChaCha8, both of which are pointers in go, so the Rand keeps the
// pointer and a kind tag instead of a virtual class.
struct RandV2Rand {
    int kind = 0; // 0 nil, 1 pcg, 2 chacha8
    RandV2PCG* pcg = nullptr;
    RandV2ChaCha8* cc = nullptr;
};

inline void rand_v2_require(const RandV2Rand* r) {
    if (r == nullptr || r->kind == 0) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
}

inline RandV2Rand* rand_v2_new(RandV2PCG* src) {
    RandV2Rand* r = new RandV2Rand();
    r->kind = 1;
    r->pcg = src;
    return r;
}

inline RandV2Rand* rand_v2_new(RandV2ChaCha8* src) {
    RandV2Rand* r = new RandV2Rand();
    r->kind = 2;
    r->cc = src;
    return r;
}

// rand.New(nil) stores a nil source in go; every later call panics.
inline RandV2Rand* rand_v2_new(std::nullptr_t) {
    return new RandV2Rand();
}

inline std::uint64_t rand_v2_uint64(RandV2Rand* r) {
    rand_v2_require(r);
    if (r->kind == 1) {
        return rand_v2_pcg_uint64(r->pcg);
    }
    return rand_v2_chacha8_uint64(r->cc);
}

inline std::int64_t rand_v2_int64(RandV2Rand* r) {
    const std::uint64_t u = rand_v2_uint64(r);
    return static_cast<std::int64_t>(u & 0x7fffffffffffffffULL);
}

inline std::uint32_t rand_v2_uint32(RandV2Rand* r) {
    return static_cast<std::uint32_t>(rand_v2_uint64(r) >> 32);
}

inline std::int32_t rand_v2_int32(RandV2Rand* r) {
    return static_cast<std::int32_t>(rand_v2_uint64(r) >> 33);
}

inline std::int64_t rand_v2_int(RandV2Rand* r) {
    const std::uint64_t u = rand_v2_uint64(r);
    return static_cast<std::int64_t>((u << 1) >> 1);
}

inline std::uint64_t rand_v2_uint(RandV2Rand* r) {
    return rand_v2_uint64(r);
}

// rand_v2_uint64n_raw is go's uint64n: power-of-two masking, otherwise the
// high half of a 64x64 multiply with Lemire's rejection step.
inline std::uint64_t rand_v2_uint64n_raw(RandV2Rand* r, std::uint64_t n) {
    if ((n & (n - 1)) == 0) {
        return rand_v2_uint64(r) & (n - 1);
    }
    unsigned __int128 prod = static_cast<unsigned __int128>(rand_v2_uint64(r))
        * n;
    std::uint64_t hi = static_cast<std::uint64_t>(prod >> 64);
    std::uint64_t lo = static_cast<std::uint64_t>(prod);
    if (lo < n) {
        const std::uint64_t thresh = (std::uint64_t{0} - n) % n;
        while (lo < thresh) {
            prod = static_cast<unsigned __int128>(rand_v2_uint64(r)) * n;
            hi = static_cast<std::uint64_t>(prod >> 64);
            lo = static_cast<std::uint64_t>(prod);
        }
    }
    return hi;
}

inline std::int64_t rand_v2_int64_n(RandV2Rand* r, std::int64_t n) {
    if (n <= 0) {
        panic(std::string("invalid argument to Int64N"));
    }
    return static_cast<std::int64_t>(
        rand_v2_uint64n_raw(r, static_cast<std::uint64_t>(n)));
}

inline std::uint64_t rand_v2_uint64_n(RandV2Rand* r, std::uint64_t n) {
    if (n == 0) {
        panic(std::string("invalid argument to Uint64N"));
    }
    return rand_v2_uint64n_raw(r, n);
}

inline std::int32_t rand_v2_int32_n(RandV2Rand* r, std::int32_t n) {
    if (n <= 0) {
        panic(std::string("invalid argument to Int32N"));
    }
    return static_cast<std::int32_t>(
        rand_v2_uint64n_raw(r, static_cast<std::uint64_t>(n)));
}

inline std::uint32_t rand_v2_uint32_n(RandV2Rand* r, std::uint32_t n) {
    if (n == 0) {
        panic(std::string("invalid argument to Uint32N"));
    }
    return static_cast<std::uint32_t>(
        rand_v2_uint64n_raw(r, static_cast<std::uint64_t>(n)));
}

inline std::int64_t rand_v2_int_n(RandV2Rand* r, std::int64_t n) {
    if (n <= 0) {
        panic(std::string("invalid argument to IntN"));
    }
    return static_cast<std::int64_t>(
        rand_v2_uint64n_raw(r, static_cast<std::uint64_t>(n)));
}

inline std::uint64_t rand_v2_uint_n(RandV2Rand* r, std::uint64_t n) {
    if (n == 0) {
        panic(std::string("invalid argument to UintN"));
    }
    return rand_v2_uint64n_raw(r, n);
}

inline double rand_v2_float64(RandV2Rand* r) {
    const std::uint64_t u = rand_v2_uint64(r);
    return static_cast<double>((u << 11) >> 11) / 9007199254740992.0;
}

inline float rand_v2_float32(RandV2Rand* r) {
    const std::uint32_t u = rand_v2_uint32(r);
    return static_cast<float>((u << 8) >> 8) / 16777216.0f;
}

inline Slice<std::int64_t> rand_v2_perm(RandV2Rand* r, std::int64_t n) {
    if (n < 0) {
        panic(std::string("runtime error: makeslice: len out of range"));
    }
    rand_v2_require(r);
    Slice<std::int64_t> p = make_slice<std::int64_t>(n);
    std::int64_t i = 0;
    while (i < n) {
        p[i] = i;
        i += 1;
    }
    i = n - 1;
    while (i > 0) {
        const std::int64_t j = static_cast<std::int64_t>(
            rand_v2_uint64n_raw(r, static_cast<std::uint64_t>(i + 1)));
        const std::int64_t tmp = p[i];
        p[i] = p[j];
        p[j] = tmp;
        i -= 1;
    }
    return p;
}

template <typename F>
inline void rand_v2_shuffle(RandV2Rand* r, std::int64_t n, F swap) {
    if (n < 0) {
        panic(std::string("invalid argument to Shuffle"));
    }
    rand_v2_require(r);
    std::int64_t i = n - 1;
    while (i > 0) {
        const std::int64_t j = static_cast<std::int64_t>(
            rand_v2_uint64n_raw(r, static_cast<std::uint64_t>(i + 1)));
        swap(i, j);
        i -= 1;
    }
}

inline double rand_v2_norm_float64(RandV2Rand* r) {
    constexpr double rn = 3.442619855899;
    while (true) {
        const std::uint64_t u = rand_v2_uint64(r);
        const std::int32_t j = static_cast<std::int32_t>(u);
        const std::uint32_t i = static_cast<std::uint32_t>(u >> 32) & 0x7f;
        double x = static_cast<double>(j) * static_cast<double>(rand_wn()[i]);
        if (rand_abs_int32(j) < rand_kn()[i]) {
            return x;
        }
        if (i == 0) {
            while (true) {
                x = -math_log(rand_v2_float64(r)) * (1.0 / rn);
                const double y = -math_log(rand_v2_float64(r));
                if (y + y >= x * x) {
                    break;
                }
            }
            if (j > 0) {
                return rn + x;
            }
            return -rn - x;
        }
        const float lhs = rand_fn()[i]
            + static_cast<float>(rand_v2_float64(r))
                * (rand_fn()[i - 1] - rand_fn()[i]);
        if (lhs < static_cast<float>(math_exp(-0.5 * x * x))) {
            return x;
        }
    }
}

inline double rand_v2_exp_float64(RandV2Rand* r) {
    constexpr double re = 7.69711747013104972;
    while (true) {
        const std::uint64_t u = rand_v2_uint64(r);
        const std::uint32_t j = static_cast<std::uint32_t>(u);
        const std::uint32_t i = static_cast<std::uint32_t>(u >> 32) & 0xff;
        const double x = static_cast<double>(j)
            * static_cast<double>(rand_we()[i]);
        if (j < rand_ke()[i]) {
            return x;
        }
        if (i == 0) {
            return re - math_log(rand_v2_float64(r));
        }
        const float lhs = rand_fe()[i]
            + static_cast<float>(rand_v2_float64(r))
                * (rand_fe()[i - 1] - rand_fe()[i]);
        if (lhs < static_cast<float>(math_exp(-x))) {
            return x;
        }
    }
}

// ------------------------------------------------------------------- zipf

struct RandV2Zipf {
    RandV2Rand* r = nullptr;
    double imax = 0;
    double v = 0;
    double q = 0;
    double s = 0;
    double oneminus_q = 0;
    double oneminus_qinv = 0;
    double hxm = 0;
    double hx0minus_hxm = 0;
};

inline double rand_v2_zipf_h(const RandV2Zipf* z, double x) {
    return math_exp(z->oneminus_q * math_log(z->v + x)) * z->oneminus_qinv;
}

inline double rand_v2_zipf_hinv(const RandV2Zipf* z, double x) {
    return math_exp(z->oneminus_qinv * math_log(z->oneminus_q * x)) - z->v;
}

inline RandV2Zipf* rand_v2_new_zipf(RandV2Rand* r, double s, double v,
                                    std::uint64_t imax) {
    if (s <= 1.0 || v < 1) {
        return nullptr;
    }
    RandV2Zipf* z = new RandV2Zipf();
    z->r = r;
    z->imax = static_cast<double>(imax);
    z->v = v;
    z->q = s;
    z->oneminus_q = 1.0 - z->q;
    z->oneminus_qinv = 1.0 / z->oneminus_q;
    z->hxm = rand_v2_zipf_h(z, z->imax + 0.5);
    z->hx0minus_hxm = rand_v2_zipf_h(z, 0.5)
        - math_exp(math_log(z->v) * (-z->q)) - z->hxm;
    z->s = 1 - rand_v2_zipf_hinv(z,
        rand_v2_zipf_h(z, 1.5) - math_exp(-z->q * math_log(z->v + 1.0)));
    return z;
}

inline std::uint64_t rand_v2_zipf_uint64(RandV2Zipf* z) {
    if (z == nullptr) {
        panic(std::string("rand: nil Zipf"));
    }
    double k = 0.0;
    while (true) {
        const double r = rand_v2_float64(z->r);
        const double ur = z->hxm + r * z->hx0minus_hxm;
        const double x = rand_v2_zipf_hinv(z, ur);
        k = math_floor(x + 0.5);
        if (k - x <= z->s) {
            break;
        }
        if (ur >= rand_v2_zipf_h(z, k + 0.5)
            - math_exp(-math_log(k + z->v) * z->q)) {
            break;
        }
    }
    return static_cast<std::uint64_t>(k);
}

// value receiver adapters: go lets a pointer receiver be called through an
// addressable value, so every method accepts either spelling.
inline std::uint64_t rand_v2_pcg_uint64(RandV2PCG& p) {
    return rand_v2_pcg_uint64(&p);
}

inline void rand_v2_pcg_seed(RandV2PCG& p, std::uint64_t s1,
                             std::uint64_t s2) {
    rand_v2_pcg_seed(&p, s1, s2);
}

inline std::uint64_t rand_v2_chacha8_uint64(RandV2ChaCha8& c) {
    return rand_v2_chacha8_uint64(&c);
}

inline void rand_v2_chacha8_seed(RandV2ChaCha8& c,
                                 const std::array<std::uint8_t, 32>& seed) {
    rand_v2_chacha8_seed(&c, seed);
}

inline std::tuple<std::int64_t, Error> rand_v2_chacha8_read(
    RandV2ChaCha8& c, Slice<std::uint8_t> p) {
    return rand_v2_chacha8_read(&c, p);
}

inline std::uint64_t rand_v2_zipf_uint64(RandV2Zipf& z) {
    return rand_v2_zipf_uint64(&z);
}

// ---------------------------------------------------------- package globals

// the package level generator is seeded with a fixed PCG so a program is
// reproducible. go seeds its global generator from the runtime instead.
inline std::mutex& rand_v2_global_mutex() {
    static std::mutex m;
    return m;
}

inline RandV2Rand* rand_v2_global() {
    static RandV2Rand* g = rand_v2_new(rand_v2_new_pcg(1, 2));
    return g;
}

inline std::int64_t rand_v2_pkg_int64() {
    std::lock_guard<std::mutex> lock(rand_v2_global_mutex());
    return rand_v2_int64(rand_v2_global());
}

inline std::uint64_t rand_v2_pkg_uint64() {
    std::lock_guard<std::mutex> lock(rand_v2_global_mutex());
    return rand_v2_uint64(rand_v2_global());
}

inline std::uint32_t rand_v2_pkg_uint32() {
    std::lock_guard<std::mutex> lock(rand_v2_global_mutex());
    return rand_v2_uint32(rand_v2_global());
}

inline std::int32_t rand_v2_pkg_int32() {
    std::lock_guard<std::mutex> lock(rand_v2_global_mutex());
    return rand_v2_int32(rand_v2_global());
}

inline std::int64_t rand_v2_pkg_int() {
    std::lock_guard<std::mutex> lock(rand_v2_global_mutex());
    return rand_v2_int(rand_v2_global());
}

inline std::uint64_t rand_v2_pkg_uint() {
    std::lock_guard<std::mutex> lock(rand_v2_global_mutex());
    return rand_v2_uint(rand_v2_global());
}

inline std::int64_t rand_v2_pkg_int64_n(std::int64_t n) {
    std::lock_guard<std::mutex> lock(rand_v2_global_mutex());
    return rand_v2_int64_n(rand_v2_global(), n);
}

inline std::uint64_t rand_v2_pkg_uint64_n(std::uint64_t n) {
    std::lock_guard<std::mutex> lock(rand_v2_global_mutex());
    return rand_v2_uint64_n(rand_v2_global(), n);
}

inline std::int32_t rand_v2_pkg_int32_n(std::int32_t n) {
    std::lock_guard<std::mutex> lock(rand_v2_global_mutex());
    return rand_v2_int32_n(rand_v2_global(), n);
}

inline std::uint32_t rand_v2_pkg_uint32_n(std::uint32_t n) {
    std::lock_guard<std::mutex> lock(rand_v2_global_mutex());
    return rand_v2_uint32_n(rand_v2_global(), n);
}

inline std::int64_t rand_v2_pkg_int_n(std::int64_t n) {
    std::lock_guard<std::mutex> lock(rand_v2_global_mutex());
    return rand_v2_int_n(rand_v2_global(), n);
}

inline std::uint64_t rand_v2_pkg_uint_n(std::uint64_t n) {
    std::lock_guard<std::mutex> lock(rand_v2_global_mutex());
    return rand_v2_uint_n(rand_v2_global(), n);
}

// go's generic rand.N: any integer type, inferred from the argument. the
// guard is written as !(n > 0) so unsigned types do not trip -wtype-limits.
template <typename Int>
inline Int rand_v2_pkg_n(Int n) {
    if (!(n > 0)) {
        panic(std::string("invalid argument to N"));
    }
    std::lock_guard<std::mutex> lock(rand_v2_global_mutex());
    return static_cast<Int>(
        rand_v2_uint64n_raw(rand_v2_global(), static_cast<std::uint64_t>(n)));
}

inline double rand_v2_pkg_float64() {
    std::lock_guard<std::mutex> lock(rand_v2_global_mutex());
    return rand_v2_float64(rand_v2_global());
}

inline float rand_v2_pkg_float32() {
    std::lock_guard<std::mutex> lock(rand_v2_global_mutex());
    return rand_v2_float32(rand_v2_global());
}

inline Slice<std::int64_t> rand_v2_pkg_perm(std::int64_t n) {
    std::lock_guard<std::mutex> lock(rand_v2_global_mutex());
    return rand_v2_perm(rand_v2_global(), n);
}

template <typename F>
inline void rand_v2_pkg_shuffle(std::int64_t n, F swap) {
    std::lock_guard<std::mutex> lock(rand_v2_global_mutex());
    rand_v2_shuffle(rand_v2_global(), n, swap);
}

inline double rand_v2_pkg_norm_float64() {
    std::lock_guard<std::mutex> lock(rand_v2_global_mutex());
    return rand_v2_norm_float64(rand_v2_global());
}

inline double rand_v2_pkg_exp_float64() {
    std::lock_guard<std::mutex> lock(rand_v2_global_mutex());
    return rand_v2_exp_float64(rand_v2_global());
}

} // namespace gocpp

#endif // GOCPP_STD_MATH_RAND_V2_V2_HPP
