#ifndef GOCPP_STD_CRYPTO_AES_AES_HPP
#define GOCPP_STD_CRYPTO_AES_AES_HPP

#ifndef GOCPP_AES_HPP
#define GOCPP_AES_HPP

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <string>
#include <tuple>
#include <vector>

// crypto/aes, crypto/des, and crypto/cipher support.
//
// go models these as interfaces (cipher.Block, cipher.BlockMode,
// cipher.Stream, cipher.AEAD). the runtime spells cipher.Block as a concrete
// CipherBlock value that can represent aes, des, or triple-des; modes and aead
// operate on that block and use its block size/kind for dispatch and messages.

namespace gocpp {

// --------------------------------------------------------------- aes tables

inline const std::uint8_t aes_sbox[256] = {
    0x63,0x7c,0x77,0x7b,0xf2,0x6b,0x6f,0xc5,0x30,0x01,0x67,0x2b,0xfe,0xd7,0xab,0x76,
    0xca,0x82,0xc9,0x7d,0xfa,0x59,0x47,0xf0,0xad,0xd4,0xa2,0xaf,0x9c,0xa4,0x72,0xc0,
    0xb7,0xfd,0x93,0x26,0x36,0x3f,0xf7,0xcc,0x34,0xa5,0xe5,0xf1,0x71,0xd8,0x31,0x15,
    0x04,0xc7,0x23,0xc3,0x18,0x96,0x05,0x9a,0x07,0x12,0x80,0xe2,0xeb,0x27,0xb2,0x75,
    0x09,0x83,0x2c,0x1a,0x1b,0x6e,0x5a,0xa0,0x52,0x3b,0xd6,0xb3,0x29,0xe3,0x2f,0x84,
    0x53,0xd1,0x00,0xed,0x20,0xfc,0xb1,0x5b,0x6a,0xcb,0xbe,0x39,0x4a,0x4c,0x58,0xcf,
    0xd0,0xef,0xaa,0xfb,0x43,0x4d,0x33,0x85,0x45,0xf9,0x02,0x7f,0x50,0x3c,0x9f,0xa8,
    0x51,0xa3,0x40,0x8f,0x92,0x9d,0x38,0xf5,0xbc,0xb6,0xda,0x21,0x10,0xff,0xf3,0xd2,
    0xcd,0x0c,0x13,0xec,0x5f,0x97,0x44,0x17,0xc4,0xa7,0x7e,0x3d,0x64,0x5d,0x19,0x73,
    0x60,0x81,0x4f,0xdc,0x22,0x2a,0x90,0x88,0x46,0xee,0xb8,0x14,0xde,0x5e,0x0b,0xdb,
    0xe0,0x32,0x3a,0x0a,0x49,0x06,0x24,0x5c,0xc2,0xd3,0xac,0x62,0x91,0x95,0xe4,0x79,
    0xe7,0xc8,0x37,0x6d,0x8d,0xd5,0x4e,0xa9,0x6c,0x56,0xf4,0xea,0x65,0x7a,0xae,0x08,
    0xba,0x78,0x25,0x2e,0x1c,0xa6,0xb4,0xc6,0xe8,0xdd,0x74,0x1f,0x4b,0xbd,0x8b,0x8a,
    0x70,0x3e,0xb5,0x66,0x48,0x03,0xf6,0x0e,0x61,0x35,0x57,0xb9,0x86,0xc1,0x1d,0x9e,
    0xe1,0xf8,0x98,0x11,0x69,0xd9,0x8e,0x94,0x9b,0x1e,0x87,0xe9,0xce,0x55,0x28,0xdf,
    0x8c,0xa1,0x89,0x0d,0xbf,0xe6,0x42,0x68,0x41,0x99,0x2d,0x0f,0xb0,0x54,0xbb,0x16};

inline const std::uint8_t aes_inv_sbox[256] = {
    0x52,0x09,0x6a,0xd5,0x30,0x36,0xa5,0x38,0xbf,0x40,0xa3,0x9e,0x81,0xf3,0xd7,0xfb,
    0x7c,0xe3,0x39,0x82,0x9b,0x2f,0xff,0x87,0x34,0x8e,0x43,0x44,0xc4,0xde,0xe9,0xcb,
    0x54,0x7b,0x94,0x32,0xa6,0xc2,0x23,0x3d,0xee,0x4c,0x95,0x0b,0x42,0xfa,0xc3,0x4e,
    0x08,0x2e,0xa1,0x66,0x28,0xd9,0x24,0xb2,0x76,0x5b,0xa2,0x49,0x6d,0x8b,0xd1,0x25,
    0x72,0xf8,0xf6,0x64,0x86,0x68,0x98,0x16,0xd4,0xa4,0x5c,0xcc,0x5d,0x65,0xb6,0x92,
    0x6c,0x70,0x48,0x50,0xfd,0xed,0xb9,0xda,0x5e,0x15,0x46,0x57,0xa7,0x8d,0x9d,0x84,
    0x90,0xd8,0xab,0x00,0x8c,0xbc,0xd3,0x0a,0xf7,0xe4,0x58,0x05,0xb8,0xb3,0x45,0x06,
    0xd0,0x2c,0x1e,0x8f,0xca,0x3f,0x0f,0x02,0xc1,0xaf,0xbd,0x03,0x01,0x13,0x8a,0x6b,
    0x3a,0x91,0x11,0x41,0x4f,0x67,0xdc,0xea,0x97,0xf2,0xcf,0xce,0xf0,0xb4,0xe6,0x73,
    0x96,0xac,0x74,0x22,0xe7,0xad,0x35,0x85,0xe2,0xf9,0x37,0xe8,0x1c,0x75,0xdf,0x6e,
    0x47,0xf1,0x1a,0x71,0x1d,0x29,0xc5,0x89,0x6f,0xb7,0x62,0x0e,0xaa,0x18,0xbe,0x1b,
    0xfc,0x56,0x3e,0x4b,0xc6,0xd2,0x79,0x20,0x9a,0xdb,0xc0,0xfe,0x78,0xcd,0x5a,0xf4,
    0x1f,0xdd,0xa8,0x33,0x88,0x07,0xc7,0x31,0xb1,0x12,0x10,0x59,0x27,0x80,0xec,0x5f,
    0x60,0x51,0x7f,0xa9,0x19,0xb5,0x4a,0x0d,0x2d,0xe5,0x7a,0x9f,0x93,0xc9,0x9c,0xef,
    0xa0,0xe0,0x3b,0x4d,0xae,0x2a,0xf5,0xb0,0xc8,0xeb,0xbb,0x3c,0x83,0x53,0x99,0x61,
    0x17,0x2b,0x04,0x7e,0xba,0x77,0xd6,0x26,0xe1,0x69,0x14,0x63,0x55,0x21,0x0c,0x7d};

// --------------------------------------------------------------- block types

enum class BlockKind : std::uint8_t { None = 0, AES = 1, DES = 2, TDES = 3 };

struct CipherBlock {
    BlockKind kind = BlockKind::None;
    // aes
    std::uint8_t rk[240] = {};
    int rounds = 0;
    // des / triple-des: 16 subkeys per DES cipher, 48 bits each stored as uint64
    std::uint64_t des_subkeys[3][16] = {};

    CipherBlock() = default;
    CipherBlock(std::nullptr_t) { kind = BlockKind::None; rounds = 0; }
    CipherBlock& operator=(std::nullptr_t) {
        kind = BlockKind::None;
        rounds = 0;
        std::memset(rk, 0, sizeof(rk));
        std::memset(des_subkeys, 0, sizeof(des_subkeys));
        return *this;
    }
};

using AesBlock = CipherBlock;

inline int cipher_block_size_bytes(const CipherBlock& b) {
    if (b.kind == BlockKind::AES) return 16;
    if (b.kind == BlockKind::DES || b.kind == BlockKind::TDES) return 8;
    return 0;
}

inline bool cipher_block_is_nil(const CipherBlock& b) {
    return b.kind == BlockKind::None;
}

inline std::string cipher_block_pkg_prefix(const CipherBlock& b) {
    if (b.kind == BlockKind::DES || b.kind == BlockKind::TDES) return "crypto/des";
    return "crypto/aes";
}

// --------------------------------------------------------------- aes impl

inline std::uint8_t aes_xtime(std::uint8_t x) {
    return static_cast<std::uint8_t>((x << 1) ^ ((x >> 7) * 0x1b));
}

inline std::uint8_t aes_mul(std::uint8_t a, std::uint8_t b) {
    std::uint8_t p = 0;
    for (int i = 0; i < 8; ++i) {
        if ((b & 1) != 0) p ^= a;
        a = aes_xtime(a);
        b >>= 1;
    }
    return p;
}

inline void aes_expand_key(CipherBlock& b, const std::uint8_t* key, int nk) {
    const int nr = nk + 6;
    b.rounds = nr;
    for (int i = 0; i < 4 * nk; ++i) b.rk[i] = key[i];
    std::uint8_t rcon = 1;
    for (int i = nk; i < 4 * (nr + 1); ++i) {
        std::uint8_t t[4];
        for (int j = 0; j < 4; ++j) t[j] = b.rk[4 * (i - 1) + j];
        if (i % nk == 0) {
            const std::uint8_t t0 = t[0];
            t[0] = static_cast<std::uint8_t>(aes_sbox[t[1]] ^ rcon);
            t[1] = aes_sbox[t[2]];
            t[2] = aes_sbox[t[3]];
            t[3] = aes_sbox[t0];
            rcon = aes_xtime(rcon);
        } else if (nk > 6 && i % nk == 4) {
            for (int j = 0; j < 4; ++j) t[j] = aes_sbox[t[j]];
        }
        for (int j = 0; j < 4; ++j) {
            b.rk[4 * i + j] = static_cast<std::uint8_t>(b.rk[4 * (i - nk) + j] ^ t[j]);
        }
    }
}

inline void aes_encrypt_block_impl(const CipherBlock& b, std::uint8_t* out,
                                   const std::uint8_t* in) {
    std::uint8_t s[16];
    for (int i = 0; i < 16; ++i) s[i] = in[i] ^ b.rk[i];
    for (int round = 1; round <= b.rounds; ++round) {
        std::uint8_t t[16];
        for (int c = 0; c < 4; ++c) {
            for (int r = 0; r < 4; ++r) {
                t[4 * c + r] = aes_sbox[s[4 * ((c + r) % 4) + r]];
            }
        }
        if (round != b.rounds) {
            for (int c = 0; c < 4; ++c) {
                const std::uint8_t a0 = t[4*c], a1 = t[4*c+1], a2 = t[4*c+2], a3 = t[4*c+3];
                const std::uint8_t x = a0 ^ a1 ^ a2 ^ a3;
                s[4*c]   = a0 ^ x ^ aes_xtime(a0 ^ a1);
                s[4*c+1] = a1 ^ x ^ aes_xtime(a1 ^ a2);
                s[4*c+2] = a2 ^ x ^ aes_xtime(a2 ^ a3);
                s[4*c+3] = a3 ^ x ^ aes_xtime(a3 ^ a0);
            }
        } else {
            for (int i = 0; i < 16; ++i) s[i] = t[i];
        }
        const int base = 16 * round;
        for (int i = 0; i < 16; ++i) s[i] ^= b.rk[base + i];
    }
    for (int i = 0; i < 16; ++i) out[i] = s[i];
}

inline void aes_decrypt_block_impl(const CipherBlock& b, std::uint8_t* out,
                                   const std::uint8_t* in) {
    std::uint8_t s[16];
    int base = 16 * b.rounds;
    for (int i = 0; i < 16; ++i) s[i] = in[i] ^ b.rk[base + i];
    for (int round = b.rounds - 1; round >= 0; --round) {
        std::uint8_t t[16];
        for (int c = 0; c < 4; ++c) {
            for (int r = 0; r < 4; ++r) {
                t[4 * c + r] = aes_inv_sbox[s[4 * ((c - r + 4) % 4) + r]];
            }
        }
        for (int i = 0; i < 16; ++i) s[i] = t[i];
        base = 16 * round;
        for (int i = 0; i < 16; ++i) s[i] ^= b.rk[base + i];
        if (round > 0) {
            for (int c = 0; c < 4; ++c) {
                const std::uint8_t a0 = s[4*c], a1 = s[4*c+1], a2 = s[4*c+2], a3 = s[4*c+3];
                s[4*c]   = aes_mul(a0,14)^aes_mul(a1,11)^aes_mul(a2,13)^aes_mul(a3,9);
                s[4*c+1] = aes_mul(a0,9)^aes_mul(a1,14)^aes_mul(a2,11)^aes_mul(a3,13);
                s[4*c+2] = aes_mul(a0,13)^aes_mul(a1,9)^aes_mul(a2,14)^aes_mul(a3,11);
                s[4*c+3] = aes_mul(a0,11)^aes_mul(a1,13)^aes_mul(a2,9)^aes_mul(a3,14);
            }
        }
    }
    for (int i = 0; i < 16; ++i) out[i] = s[i];
}

inline std::tuple<CipherBlock, Error> aes_new_cipher(Slice<std::uint8_t> key) {
    const int n = static_cast<int>(key.len);
    if (n != 16 && n != 24 && n != 32) {
        return std::make_tuple(
            CipherBlock{},
            new_error("crypto/aes: invalid key size " + std::to_string(n)));
    }
    CipherBlock b;
    b.kind = BlockKind::AES;
    const std::uint8_t* kp = (key.buf == nullptr ? nullptr : key.buf->data() + key.off);
    aes_expand_key(b, kp, n / 4);
    return std::make_tuple(b, Error{});
}

// --------------------------------------------------------------- des impl

// DES tables and permutation helpers (standard values).
inline std::uint64_t des_permute(std::uint64_t in, const int* table, int n, int in_bits) {
    std::uint64_t out = 0;
    for (int i = 0; i < n; ++i) {
        int bit = table[i];
        // bit positions in tables are 1-based from MSB of in_bits
        int shift = in_bits - bit;
        std::uint64_t b = (in >> shift) & 1ull;
        out = (out << 1) | b;
    }
    return out;
}

inline std::uint64_t des_permute_block64(std::uint64_t in, const int* table, int n) {
    // block bits numbered 1..64 from MSB
    std::uint64_t out = 0;
    for (int i = 0; i < n; ++i) {
        int bit = table[i];
        int shift = 64 - bit;
        std::uint64_t b = (in >> shift) & 1ull;
        out = (out << 1) | b;
    }
    return out;
}

inline const int DES_IP[64] = {
    58,50,42,34,26,18,10,2,60,52,44,36,28,20,12,4,
    62,54,46,38,30,22,14,6,64,56,48,40,32,24,16,8,
    57,49,41,33,25,17,9,1,59,51,43,35,27,19,11,3,
    61,53,45,37,29,21,13,5,63,55,47,39,31,23,15,7};
inline const int DES_FP[64] = {
    40,8,48,16,56,24,64,32,39,7,47,15,55,23,63,31,
    38,6,46,14,54,22,62,30,37,5,45,13,53,21,61,29,
    36,4,44,12,52,20,60,28,35,3,43,11,51,19,59,27,
    34,2,42,10,50,18,58,26,33,1,41,9,49,17,57,25};
inline const int DES_E[48] = {
    32,1,2,3,4,5,4,5,6,7,8,9,8,9,10,11,12,13,12,13,14,15,16,17,
    16,17,18,19,20,21,20,21,22,23,24,25,24,25,26,27,28,29,28,29,30,31,32,1};
inline const int DES_P[32] = {
    16,7,20,21,29,12,28,17,1,15,23,26,5,18,31,10,
    2,8,24,14,32,27,3,9,19,13,30,6,22,11,4,25};
inline const int DES_PC1[56] = {
    57,49,41,33,25,17,9,1,58,50,42,34,26,18,10,2,59,51,43,35,27,19,11,3,60,52,44,36,
    63,55,47,39,31,23,15,7,62,54,46,38,30,22,14,6,61,53,45,37,29,21,13,5,28,20,12,4};
inline const int DES_PC2[48] = {
    14,17,11,24,1,5,3,28,15,6,21,10,23,19,12,4,26,8,16,7,27,20,13,2,
    41,52,31,37,47,55,30,40,51,45,33,48,44,49,39,56,34,53,46,42,50,36,29,32};
inline const int DES_SHIFTS[16] = {1,1,2,2,2,2,2,2,1,2,2,2,2,2,2,1};

inline const std::uint8_t DES_S[8][64] = {
    {14,4,13,1,2,15,11,8,3,10,6,12,5,9,0,7,0,15,7,4,14,2,13,1,10,6,12,11,9,5,3,8,
     4,1,14,8,13,6,2,11,15,12,9,7,3,10,5,0,15,12,8,2,4,9,1,7,5,11,3,14,10,0,6,13},
    {15,1,8,14,6,11,3,4,9,7,2,13,12,0,5,10,3,13,4,7,15,2,8,14,12,0,1,10,6,9,11,5,
     0,14,7,11,10,4,13,1,5,8,12,6,9,3,2,15,13,8,10,1,3,15,4,2,11,6,7,12,0,5,14,9},
    {10,0,9,14,6,3,15,5,1,13,12,7,11,4,2,8,13,7,0,9,3,4,6,10,2,8,5,14,12,11,15,1,
     13,6,4,9,8,15,3,0,11,1,2,12,5,10,14,7,1,10,13,0,6,9,8,7,4,15,14,3,11,5,2,12},
    {7,13,14,3,0,6,9,10,1,2,8,5,11,12,4,15,13,8,11,5,6,15,0,3,4,7,2,12,1,10,14,9,
     10,6,9,0,12,11,7,13,15,1,3,14,5,2,8,4,3,15,0,6,10,1,13,8,9,4,5,11,12,7,2,14},
    {2,12,4,1,7,10,11,6,8,5,3,15,13,0,14,9,14,11,2,12,4,7,13,1,5,0,15,10,3,9,8,6,
     4,2,1,11,10,13,7,8,15,9,12,5,6,3,0,14,11,8,12,7,1,14,2,13,6,15,0,9,10,4,5,3},
    {12,1,10,15,9,2,6,8,0,13,3,4,14,7,5,11,10,15,4,2,7,12,9,5,6,1,13,14,0,11,3,8,
     9,14,15,5,2,8,12,3,7,0,4,10,1,13,11,6,4,3,2,12,9,5,15,10,11,14,1,7,6,0,8,13},
    {4,11,2,14,15,0,8,13,3,12,9,7,5,10,6,1,13,0,11,7,4,9,1,10,14,3,5,12,2,15,8,6,
     1,4,11,13,12,3,7,14,10,15,6,8,0,5,9,2,6,11,13,8,1,4,10,7,9,5,0,15,14,2,3,12},
    {13,2,8,4,6,15,11,1,10,9,3,14,5,0,12,7,1,15,13,8,10,3,7,4,12,5,6,11,0,14,9,2,
     7,11,4,1,9,12,14,2,0,6,10,13,15,3,5,8,2,1,14,7,4,10,8,13,15,12,9,0,3,5,6,11}};

inline std::uint32_t des_rol28(std::uint32_t v, int n) {
    v &= 0x0FFFFFFFu;
    return ((v << n) | (v >> (28 - n))) & 0x0FFFFFFFu;
}

inline void des_key_schedule(const std::uint8_t key8[8], std::uint64_t subkeys[16]) {
    std::uint64_t key64 = 0;
    for (int i = 0; i < 8; ++i) key64 = (key64 << 8) | key8[i];
    std::uint64_t perm = 0;
    for (int i = 0; i < 56; ++i) {
        int bit = DES_PC1[i];
        int shift = 64 - bit;
        std::uint64_t b = (key64 >> shift) & 1ull;
        perm = (perm << 1) | b;
    }
    std::uint32_t c = static_cast<std::uint32_t>((perm >> 28) & 0x0FFFFFFFu);
    std::uint32_t d = static_cast<std::uint32_t>(perm & 0x0FFFFFFFu);
    for (int round = 0; round < 16; ++round) {
        c = des_rol28(c, DES_SHIFTS[round]);
        d = des_rol28(d, DES_SHIFTS[round]);
        std::uint64_t cd = (static_cast<std::uint64_t>(c) << 28) | d; // 56 bits
        std::uint64_t sk = 0;
        for (int i = 0; i < 48; ++i) {
            int bit = DES_PC2[i];
            int shift = 56 - bit;
            std::uint64_t b = (cd >> shift) & 1ull;
            sk = (sk << 1) | b;
        }
        subkeys[round] = sk;
    }
}

inline std::uint32_t des_feistel(std::uint32_t r32, std::uint64_t subkey) {
    // expand 32 -> 48
    std::uint64_t e = 0;
    for (int i = 0; i < 48; ++i) {
        int bit = DES_E[i];
        int shift = 32 - bit;
        std::uint64_t b = (static_cast<std::uint64_t>(r32) >> shift) & 1ull;
        e = (e << 1) | b;
    }
    e ^= subkey;
    std::uint32_t s_out = 0;
    for (int i = 0; i < 8; ++i) {
        int shift = 42 - 6 * i;
        std::uint8_t six = static_cast<std::uint8_t>((e >> shift) & 0x3Fu);
        int row = ((six & 0x20) >> 4) | (six & 0x01);
        int col = (six >> 1) & 0x0F;
        s_out = (s_out << 4) | DES_S[i][row * 16 + col];
    }
    std::uint32_t p = 0;
    for (int i = 0; i < 32; ++i) {
        int bit = DES_P[i];
        int shift = 32 - bit;
        std::uint64_t b = (static_cast<std::uint64_t>(s_out) >> shift) & 1ull;
        p = (p << 1) | static_cast<std::uint32_t>(b);
    }
    return p;
}

inline void des_crypt_block(const std::uint64_t subkeys[16], bool encrypt,
                            std::uint8_t out8[8], const std::uint8_t in8[8]) {
    std::uint64_t in64 = 0;
    for (int i = 0; i < 8; ++i) in64 = (in64 << 8) | in8[i];
    // initial permutation
    std::uint64_t ip = 0;
    for (int i = 0; i < 64; ++i) {
        int bit = DES_IP[i];
        int shift = 64 - bit;
        ip = (ip << 1) | ((in64 >> shift) & 1ull);
    }
    std::uint32_t l = static_cast<std::uint32_t>((ip >> 32) & 0xFFFFFFFFu);
    std::uint32_t r = static_cast<std::uint32_t>(ip & 0xFFFFFFFFu);
    for (int round = 0; round < 16; ++round) {
        int idx = encrypt ? round : (15 - round);
        std::uint32_t f = des_feistel(r, subkeys[idx]);
        std::uint32_t nl = r;
        std::uint32_t nr = l ^ f;
        l = nl;
        r = nr;
    }
    std::uint64_t preout = (static_cast<std::uint64_t>(r) << 32) | l; // swap
    std::uint64_t fp = 0;
    for (int i = 0; i < 64; ++i) {
        int bit = DES_FP[i];
        int shift = 64 - bit;
        fp = (fp << 1) | ((preout >> shift) & 1ull);
    }
    for (int i = 7; i >= 0; --i) {
        out8[i] = static_cast<std::uint8_t>(fp & 0xFFu);
        fp >>= 8;
    }
}

inline std::tuple<CipherBlock, Error> des_new_cipher(Slice<std::uint8_t> key) {
    if (key.len != 8) {
        return std::make_tuple(
            CipherBlock{},
            new_error("crypto/des: invalid key size " + std::to_string(key.len)));
    }
    CipherBlock b;
    b.kind = BlockKind::DES;
    std::uint8_t k[8];
    for (int i = 0; i < 8; ++i) k[i] = key[static_cast<std::size_t>(i)];
    des_key_schedule(k, b.des_subkeys[0]);
    return std::make_tuple(b, Error{});
}

inline std::tuple<CipherBlock, Error> des_new_triple_cipher(Slice<std::uint8_t> key) {
    if (key.len != 24) {
        return std::make_tuple(
            CipherBlock{},
            new_error("crypto/des: invalid key size " + std::to_string(key.len)));
    }
    CipherBlock b;
    b.kind = BlockKind::TDES;
    for (int part = 0; part < 3; ++part) {
        std::uint8_t k[8];
        for (int i = 0; i < 8; ++i) k[i] = key[static_cast<std::size_t>(part * 8 + i)];
        des_key_schedule(k, b.des_subkeys[part]);
    }
    return std::make_tuple(b, Error{});
}

inline void cipher_block_crypt_impl(const CipherBlock& b, bool encrypt,
                                    std::uint8_t* dst, const std::uint8_t* src) {
    if (b.kind == BlockKind::AES) {
        if (encrypt) aes_encrypt_block_impl(b, dst, src);
        else aes_decrypt_block_impl(b, dst, src);
        return;
    }
    if (b.kind == BlockKind::DES) {
        des_crypt_block(b.des_subkeys[0], encrypt, dst, src);
        return;
    }
    if (b.kind == BlockKind::TDES) {
        // EDE: encrypt with k1, decrypt with k2, encrypt with k3
        std::uint8_t tmp1[8], tmp2[8];
        if (encrypt) {
            des_crypt_block(b.des_subkeys[0], true, tmp1, src);
            des_crypt_block(b.des_subkeys[1], false, tmp2, tmp1);
            des_crypt_block(b.des_subkeys[2], true, dst, tmp2);
        } else {
            des_crypt_block(b.des_subkeys[2], false, tmp1, src);
            des_crypt_block(b.des_subkeys[1], true, tmp2, tmp1);
            des_crypt_block(b.des_subkeys[0], false, dst, tmp2);
        }
        return;
    }
}

inline void cipher_block_encrypt(CipherBlock b, Slice<std::uint8_t> dst,
                                 Slice<std::uint8_t> src) {
    if (cipher_block_is_nil(b)) {
        panic("runtime error: invalid memory address or nil pointer dereference");
    }
    const int bs = cipher_block_size_bytes(b);
    const std::string prefix = cipher_block_pkg_prefix(b);
    if (static_cast<int>(src.len) < bs) {
        panic(prefix + ": input not full block");
    }
    if (static_cast<int>(dst.len) < bs) {
        panic(prefix + ": output not full block");
    }
    std::uint8_t* dp = dst.buf == nullptr ? nullptr : dst.buf->data() + dst.off;
    const std::uint8_t* sp = src.buf == nullptr ? nullptr : src.buf->data() + src.off;
    cipher_block_crypt_impl(b, true, dp, sp);
}

inline void cipher_block_decrypt(CipherBlock b, Slice<std::uint8_t> dst,
                                 Slice<std::uint8_t> src) {
    if (cipher_block_is_nil(b)) {
        panic("runtime error: invalid memory address or nil pointer dereference");
    }
    const int bs = cipher_block_size_bytes(b);
    const std::string prefix = cipher_block_pkg_prefix(b);
    if (static_cast<int>(src.len) < bs) {
        panic(prefix + ": input not full block");
    }
    if (static_cast<int>(dst.len) < bs) {
        panic(prefix + ": output not full block");
    }
    std::uint8_t* dp = dst.buf == nullptr ? nullptr : dst.buf->data() + dst.off;
    const std::uint8_t* sp = src.buf == nullptr ? nullptr : src.buf->data() + src.off;
    cipher_block_crypt_impl(b, false, dp, sp);
}

inline int cipher_block_block_size(CipherBlock b) {
    if (cipher_block_is_nil(b)) {
        panic("runtime error: invalid memory address or nil pointer dereference");
    }
    return cipher_block_size_bytes(b);
}

// ------------------------------------------------------------ cbc block mode

struct CbcState {
    CipherBlock block;
    std::vector<std::uint8_t> iv;
    bool decrypt = false;
};

struct CbcMode {
    std::shared_ptr<CbcState> st;
    CbcMode() = default;
    CbcMode(std::shared_ptr<CbcState> s) : st(std::move(s)) {}
    CbcMode(std::nullptr_t) {}
    CbcMode& operator=(std::nullptr_t) { st.reset(); return *this; }
};

inline CbcMode cipher_new_cbc_encrypter(CipherBlock b, Slice<std::uint8_t> iv) {
    if (cipher_block_is_nil(b)) {
        panic("runtime error: invalid memory address or nil pointer dereference");
    }
    const int bs = cipher_block_size_bytes(b);
    if (static_cast<int>(iv.len) != bs) {
        panic("cipher.NewCBCEncrypter: IV length must equal block size");
    }
    auto st = std::make_shared<CbcState>();
    st->block = b;
    st->decrypt = false;
    st->iv.assign(iv.buf->data() + iv.off, iv.buf->data() + iv.off + iv.len);
    return CbcMode{st};
}

inline CbcMode cipher_new_cbc_decrypter(CipherBlock b, Slice<std::uint8_t> iv) {
    if (cipher_block_is_nil(b)) {
        panic("runtime error: invalid memory address or nil pointer dereference");
    }
    const int bs = cipher_block_size_bytes(b);
    if (static_cast<int>(iv.len) != bs) {
        panic("cipher.NewCBCDecrypter: IV length must equal block size");
    }
    auto st = std::make_shared<CbcState>();
    st->block = b;
    st->decrypt = true;
    st->iv.assign(iv.buf->data() + iv.off, iv.buf->data() + iv.off + iv.len);
    return CbcMode{st};
}

inline int cipher_mode_block_size(CbcMode m) {
    if (m.st == nullptr) {
        panic("runtime error: invalid memory address or nil pointer dereference");
    }
    return cipher_block_size_bytes(m.st->block);
}

inline void cipher_mode_crypt_blocks(CbcMode m, Slice<std::uint8_t> dst,
                                     Slice<std::uint8_t> src) {
    if (m.st == nullptr) {
        panic("runtime error: invalid memory address or nil pointer dereference");
    }
    CbcState& st = *m.st;
    const int bs = cipher_block_size_bytes(st.block);
    if (src.len % static_cast<std::size_t>(bs) != 0) {
        panic("crypto/cipher: input not full blocks");
    }
    if (dst.len < src.len) {
        panic("crypto/cipher: output smaller than input");
    }
    std::uint8_t* dp = dst.buf == nullptr ? nullptr : dst.buf->data() + dst.off;
    const std::uint8_t* sp = src.buf == nullptr ? nullptr : src.buf->data() + src.off;
    std::size_t i = 0;
    std::vector<std::uint8_t> tmp(static_cast<std::size_t>(bs));
    std::vector<std::uint8_t> p(static_cast<std::size_t>(bs));
    std::vector<std::uint8_t> x(static_cast<std::size_t>(bs));
    if (st.decrypt) {
        while (i < src.len) {
            for (int j = 0; j < bs; ++j) tmp[static_cast<std::size_t>(j)] = sp[i + static_cast<std::size_t>(j)];
            cipher_block_crypt_impl(st.block, false, p.data(), tmp.data());
            for (int j = 0; j < bs; ++j) {
                dp[i + static_cast<std::size_t>(j)] = static_cast<std::uint8_t>(p[static_cast<std::size_t>(j)] ^ st.iv[static_cast<std::size_t>(j)]);
                st.iv[static_cast<std::size_t>(j)] = tmp[static_cast<std::size_t>(j)];
            }
            i += static_cast<std::size_t>(bs);
        }
    } else {
        while (i < src.len) {
            for (int j = 0; j < bs; ++j) {
                x[static_cast<std::size_t>(j)] = static_cast<std::uint8_t>(sp[i + static_cast<std::size_t>(j)] ^ st.iv[static_cast<std::size_t>(j)]);
            }
            cipher_block_crypt_impl(st.block, true, st.iv.data(), x.data());
            for (int j = 0; j < bs; ++j) dp[i + static_cast<std::size_t>(j)] = st.iv[static_cast<std::size_t>(j)];
            i += static_cast<std::size_t>(bs);
        }
    }
}

// --------------------------------------------------------- ctr/ofb/cfb modes

struct CipherStreamState {
    CipherBlock block;
    std::vector<std::uint8_t> state;
    std::vector<std::uint8_t> ks;
    int used = 0;
    // 0 = ctr, 1 = ofb, 2 = cfb encrypt, 3 = cfb decrypt.
    int kind = 0;
};

struct CipherStream {
    std::shared_ptr<CipherStreamState> st;
    CipherStream() = default;
    CipherStream(std::shared_ptr<CipherStreamState> s) : st(std::move(s)) {}
    CipherStream(std::nullptr_t) {}
    CipherStream& operator=(std::nullptr_t) { st.reset(); return *this; }
};

inline void cipher_inc_be(std::uint8_t* p, int n) {
    for (int i = n - 1; i >= 0; --i) {
        p[i] = static_cast<std::uint8_t>(p[i] + 1);
        if (p[i] != 0) break;
    }
}

inline CipherStream cipher_stream_new(CipherBlock b, Slice<std::uint8_t> iv,
                                      int kind) {
    auto st = std::make_shared<CipherStreamState>();
    st->block = b;
    st->kind = kind;
    const int bs = cipher_block_size_bytes(b);
    st->state.assign(iv.buf->data() + iv.off, iv.buf->data() + iv.off + iv.len);
    st->ks.assign(static_cast<std::size_t>(bs), 0);
    st->used = bs;
    return CipherStream{st};
}

inline CipherStream cipher_new_ctr(CipherBlock b, Slice<std::uint8_t> iv) {
    if (cipher_block_is_nil(b)) {
        panic("runtime error: invalid memory address or nil pointer dereference");
    }
    const int bs = cipher_block_size_bytes(b);
    if (static_cast<int>(iv.len) != bs) {
        // aes fast path historically reports "bad IV length"
        if (b.kind == BlockKind::AES) {
            panic("bad IV length");
        }
        panic("cipher.NewCTR: IV length must equal block size");
    }
    return cipher_stream_new(b, iv, 0);
}

inline CipherStream cipher_new_ofb(CipherBlock b, Slice<std::uint8_t> iv) {
    if (cipher_block_is_nil(b)) {
        panic("runtime error: invalid memory address or nil pointer dereference");
    }
    const int bs = cipher_block_size_bytes(b);
    if (static_cast<int>(iv.len) != bs) {
        panic("cipher.NewOFB: IV length must equal block size");
    }
    return cipher_stream_new(b, iv, 1);
}

inline CipherStream cipher_new_cfb_encrypter(CipherBlock b,
                                             Slice<std::uint8_t> iv) {
    if (cipher_block_is_nil(b)) {
        panic("runtime error: invalid memory address or nil pointer dereference");
    }
    const int bs = cipher_block_size_bytes(b);
    if (static_cast<int>(iv.len) != bs) {
        panic("cipher.newCFB: IV length must equal block size");
    }
    return cipher_stream_new(b, iv, 2);
}

inline CipherStream cipher_new_cfb_decrypter(CipherBlock b,
                                             Slice<std::uint8_t> iv) {
    if (cipher_block_is_nil(b)) {
        panic("runtime error: invalid memory address or nil pointer dereference");
    }
    const int bs = cipher_block_size_bytes(b);
    if (static_cast<int>(iv.len) != bs) {
        panic("cipher.newCFB: IV length must equal block size");
    }
    return cipher_stream_new(b, iv, 3);
}

inline void cipher_stream_xor_key_stream(CipherStream s,
                                         Slice<std::uint8_t> dst,
                                         Slice<std::uint8_t> src) {
    if (s.st == nullptr) {
        panic("runtime error: invalid memory address or nil pointer dereference");
    }
    CipherStreamState& st = *s.st;
    std::uint8_t* dp = dst.buf == nullptr ? nullptr : dst.buf->data() + dst.off;
    const std::uint8_t* sp = src.buf == nullptr ? nullptr : src.buf->data() + src.off;
    if (dst.len < src.len) {
        if (st.kind == 0 && st.block.kind == BlockKind::AES) {
            panic("crypto/aes: len(dst) < len(src)");
        }
        panic("crypto/cipher: output smaller than input");
    }
    const int bs = cipher_block_size_bytes(st.block);
    std::size_t i = 0;
    while (i < src.len) {
        if (st.used >= bs) {
            if (st.kind == 0) { // ctr
                cipher_block_crypt_impl(st.block, true, st.ks.data(), st.state.data());
                cipher_inc_be(st.state.data(), bs);
            } else if (st.kind == 1) { // ofb
                cipher_block_crypt_impl(st.block, true, st.state.data(), st.state.data());
                std::copy(st.state.begin(), st.state.end(), st.ks.begin());
            } else { // cfb enc/dec: keystream is E(state)
                cipher_block_crypt_impl(st.block, true, st.ks.data(), st.state.data());
            }
            st.used = 0;
        }
        const std::uint8_t c = sp[i];
        const std::uint8_t o = static_cast<std::uint8_t>(c ^ st.ks[static_cast<std::size_t>(st.used)]);
        dp[i] = o;
        if (st.kind == 2) { // cfb encrypt: feedback ciphertext
            st.state[static_cast<std::size_t>(st.used)] = o;
        } else if (st.kind == 3) { // cfb decrypt: feedback ciphertext (input)
            st.state[static_cast<std::size_t>(st.used)] = c;
        }
        st.used += 1;
        i += 1;
    }
}

// ---------------------------------------------------------------------- gcm
// gcm requires a 128-bit block cipher (aes in this runtime).

struct GcmAead {
    CipherBlock block;
    int nonce_size = 12;
    int tag_size = 16;
    GcmAead() = default;
    GcmAead(std::nullptr_t) {}
    GcmAead& operator=(std::nullptr_t) {
        block = nullptr;
        nonce_size = 12;
        tag_size = 16;
        return *this;
    }
};

struct GcmField {
    std::uint64_t hi = 0;
    std::uint64_t lo = 0;
};

inline std::uint64_t gcm_be64(const std::uint8_t* p) {
    std::uint64_t v = 0;
    for (int i = 0; i < 8; ++i) v = (v << 8) | p[i];
    return v;
}

inline void gcm_put_be64(std::uint8_t* p, std::uint64_t v) {
    for (int i = 7; i >= 0; --i) { p[i] = static_cast<std::uint8_t>(v & 0xff); v >>= 8; }
}

inline GcmField gcm_mul(GcmField x, GcmField y) {
    GcmField z;
    GcmField v = y;
    for (int i = 0; i < 128; ++i) {
        std::uint64_t bit = (i < 64) ? ((x.hi >> (63 - i)) & 1) : ((x.lo >> (127 - i)) & 1);
        if (bit != 0) { z.hi ^= v.hi; z.lo ^= v.lo; }
        const std::uint64_t lsb = v.lo & 1;
        v.lo = (v.lo >> 1) | ((v.hi & 1) << 63);
        v.hi >>= 1;
        if (lsb != 0) v.hi ^= 0xE100000000000000ULL;
    }
    return z;
}

inline void gcm_ghash_update(GcmField& y, GcmField h, const std::uint8_t* data, std::size_t n) {
    std::size_t i = 0;
    while (i + 16 <= n) {
        y.hi ^= gcm_be64(data + i);
        y.lo ^= gcm_be64(data + i + 8);
        y = gcm_mul(y, h);
        i += 16;
    }
    if (i < n) {
        std::uint8_t block[16] = {};
        std::memcpy(block, data + i, n - i);
        y.hi ^= gcm_be64(block);
        y.lo ^= gcm_be64(block + 8);
        y = gcm_mul(y, h);
    }
}

inline void gcm_inc32(std::uint8_t* ctr) {
    std::uint32_t v = (static_cast<std::uint32_t>(ctr[12]) << 24)
        | (static_cast<std::uint32_t>(ctr[13]) << 16)
        | (static_cast<std::uint32_t>(ctr[14]) << 8)
        | static_cast<std::uint32_t>(ctr[15]);
    v += 1;
    ctr[12] = static_cast<std::uint8_t>(v >> 24);
    ctr[13] = static_cast<std::uint8_t>(v >> 16);
    ctr[14] = static_cast<std::uint8_t>(v >> 8);
    ctr[15] = static_cast<std::uint8_t>(v);
}

inline void gcm_ctr_crypt(const CipherBlock& b, std::uint8_t* ctr,
                          const std::uint8_t* src, std::uint8_t* dst,
                          std::size_t n) {
    std::size_t i = 0;
    while (i < n) {
        std::uint8_t mask[16];
        cipher_block_crypt_impl(b, true, mask, ctr);
        gcm_inc32(ctr);
        std::size_t j = 0;
        while (j < 16 && i < n) {
            dst[i] = static_cast<std::uint8_t>(src[i] ^ mask[j]);
            i += 1; j += 1;
        }
    }
}

inline void gcm_derive_counter(const CipherBlock& b, const std::uint8_t* nonce,
                               std::size_t n, std::uint8_t* counter) {
    if (n == 12) {
        std::memcpy(counter, nonce, 12);
        counter[12] = 0; counter[13] = 0; counter[14] = 0; counter[15] = 1;
        return;
    }
    std::uint8_t hb[16]; std::uint8_t zero[16] = {};
    cipher_block_crypt_impl(b, true, hb, zero);
    GcmField h{gcm_be64(hb), gcm_be64(hb + 8)};
    GcmField y;
    gcm_ghash_update(y, h, nonce, n);
    std::uint8_t lenblock[16] = {};
    gcm_put_be64(lenblock + 8, static_cast<std::uint64_t>(n) * 8);
    y.hi ^= gcm_be64(lenblock); y.lo ^= gcm_be64(lenblock + 8);
    y = gcm_mul(y, h);
    gcm_put_be64(counter, y.hi); gcm_put_be64(counter + 8, y.lo);
}

inline void gcm_auth(const CipherBlock& b, const std::uint8_t* tag_mask,
                     const std::uint8_t* ct, std::size_t ct_len,
                     const std::uint8_t* aad, std::size_t aad_len,
                     std::uint8_t* out) {
    std::uint8_t hb[16]; std::uint8_t zero[16] = {};
    cipher_block_crypt_impl(b, true, hb, zero);
    GcmField h{gcm_be64(hb), gcm_be64(hb + 8)};
    GcmField y;
    gcm_ghash_update(y, h, aad, aad_len);
    gcm_ghash_update(y, h, ct, ct_len);
    std::uint8_t lenblock[16] = {};
    gcm_put_be64(lenblock, static_cast<std::uint64_t>(aad_len) * 8);
    gcm_put_be64(lenblock + 8, static_cast<std::uint64_t>(ct_len) * 8);
    y.hi ^= gcm_be64(lenblock); y.lo ^= gcm_be64(lenblock + 8);
    y = gcm_mul(y, h);
    std::uint8_t s[16];
    gcm_put_be64(s, y.hi); gcm_put_be64(s + 8, y.lo);
    for (int i = 0; i < 16; ++i) out[i] = static_cast<std::uint8_t>(s[i] ^ tag_mask[i]);
}

inline std::tuple<GcmAead, Error> cipher_gcm_new(CipherBlock b,
                                                 std::int64_t nonce_size,
                                                 std::int64_t tag_size) {
    if (cipher_block_is_nil(b)) {
        panic("runtime error: invalid memory address or nil pointer dereference");
    }
    if (cipher_block_size_bytes(b) != 16) {
        return std::make_tuple(GcmAead{},
            new_error("cipher: NewGCM requires 128-bit block cipher"));
    }
    if (tag_size < 12 || tag_size > 16) {
        return std::make_tuple(GcmAead{},
            new_error("cipher: incorrect tag size given to GCM"));
    }
    if (nonce_size <= 0 || nonce_size > static_cast<std::int64_t>(std::numeric_limits<int>::max())) {
        return std::make_tuple(GcmAead{},
            new_error("cipher: the nonce can't have zero length"));
    }
    GcmAead g;
    g.block = b;
    g.nonce_size = static_cast<int>(nonce_size);
    g.tag_size = static_cast<int>(tag_size);
    return std::make_tuple(g, Error{});
}

inline std::tuple<GcmAead, Error> cipher_new_gcm(CipherBlock b) {
    return cipher_gcm_new(b, 12, 16);
}
inline std::tuple<GcmAead, Error> cipher_new_gcm_nonce(CipherBlock b, std::int64_t size) {
    return cipher_gcm_new(b, size, 16);
}
inline std::tuple<GcmAead, Error> cipher_new_gcm_tag(CipherBlock b, std::int64_t size) {
    return cipher_gcm_new(b, 12, size);
}

inline int cipher_aead_nonce_size(GcmAead g) {
    if (cipher_block_is_nil(g.block)) {
        panic("runtime error: invalid memory address or nil pointer dereference");
    }
    return g.nonce_size;
}

inline int cipher_aead_overhead(GcmAead g) {
    if (cipher_block_is_nil(g.block)) {
        panic("runtime error: invalid memory address or nil pointer dereference");
    }
    return g.tag_size;
}

inline Slice<std::uint8_t> cipher_aead_seal(GcmAead g,
                                            Slice<std::uint8_t> dst,
                                            Slice<std::uint8_t> nonce,
                                            Slice<std::uint8_t> plaintext,
                                            Slice<std::uint8_t> aad) {
    if (cipher_block_is_nil(g.block)) {
        panic("runtime error: invalid memory address or nil pointer dereference");
    }
    if (nonce.len != static_cast<std::size_t>(g.nonce_size)) {
        panic("crypto/cipher: incorrect nonce length given to GCM");
    }
    const std::uint8_t* np = nonce.buf == nullptr ? nullptr : nonce.buf->data() + nonce.off;
    const std::uint8_t* pp = plaintext.len == 0 || plaintext.buf == nullptr ? nullptr : plaintext.buf->data() + plaintext.off;
    const std::uint8_t* ap = aad.len == 0 || aad.buf == nullptr ? nullptr : aad.buf->data() + aad.off;

    std::uint8_t counter[16];
    gcm_derive_counter(g.block, np, nonce.len, counter);
    std::uint8_t tag_mask[16];
    cipher_block_crypt_impl(g.block, true, tag_mask, counter);
    gcm_inc32(counter);

    std::vector<std::uint8_t> ct(plaintext.len);
    gcm_ctr_crypt(g.block, counter, pp, ct.data(), plaintext.len);

    std::uint8_t tag[16];
    gcm_auth(g.block, tag_mask, ct.data(), ct.size(), ap, aad.len, tag);

    Slice<std::uint8_t> out = dst;
    slice_grow(out, plaintext.len + static_cast<std::size_t>(g.tag_size));
    std::uint8_t* op = out.buf->data() + out.off + out.len;
    if (plaintext.len > 0) std::memcpy(op, ct.data(), plaintext.len);
    std::memcpy(op + plaintext.len, tag, static_cast<std::size_t>(g.tag_size));
    out.len += plaintext.len + static_cast<std::size_t>(g.tag_size);
    return out;
}

inline std::tuple<Slice<std::uint8_t>, Error> cipher_aead_open(
    GcmAead g, Slice<std::uint8_t> dst, Slice<std::uint8_t> nonce,
    Slice<std::uint8_t> ciphertext, Slice<std::uint8_t> aad) {
    if (cipher_block_is_nil(g.block)) {
        panic("runtime error: invalid memory address or nil pointer dereference");
    }
    if (nonce.len != static_cast<std::size_t>(g.nonce_size)) {
        panic("crypto/cipher: incorrect nonce length given to GCM");
    }
    if (ciphertext.len < static_cast<std::size_t>(g.tag_size)) {
        return std::make_tuple(Slice<std::uint8_t>(nullptr),
                               new_error("cipher: message authentication failed"));
    }
    const std::size_t ct_len = ciphertext.len - static_cast<std::size_t>(g.tag_size);
    const std::uint8_t* cp = ciphertext.buf == nullptr ? nullptr : ciphertext.buf->data() + ciphertext.off;
    const std::uint8_t* np = nonce.buf == nullptr ? nullptr : nonce.buf->data() + nonce.off;
    const std::uint8_t* ap = aad.len == 0 || aad.buf == nullptr ? nullptr : aad.buf->data() + aad.off;

    std::uint8_t counter[16];
    gcm_derive_counter(g.block, np, nonce.len, counter);
    std::uint8_t tag_mask[16];
    cipher_block_crypt_impl(g.block, true, tag_mask, counter);
    gcm_inc32(counter);

    std::uint8_t expected[16];
    gcm_auth(g.block, tag_mask, cp, ct_len, ap, aad.len, expected);

    std::uint8_t diff = 0;
    for (std::size_t i = 0; i < static_cast<std::size_t>(g.tag_size); ++i) {
        diff |= static_cast<std::uint8_t>(expected[i] ^ cp[ct_len + i]);
    }
    if (diff != 0) {
        return std::make_tuple(Slice<std::uint8_t>(nullptr),
                               new_error("cipher: message authentication failed"));
    }

    Slice<std::uint8_t> out = dst;
    slice_grow(out, ct_len);
    std::uint8_t* op = out.buf->data() + out.off + out.len;
    gcm_ctr_crypt(g.block, counter, cp, op, ct_len);
    out.len += ct_len;
    return std::make_tuple(out, Error{});
}

// printing
inline void write_value(std::ostream& out, const CipherBlock&) { out << "{}"; }
inline void write_value(std::ostream& out, const CbcMode&) { out << "{}"; }
inline void write_value(std::ostream& out, const CipherStream&) { out << "{}"; }
inline void write_value(std::ostream& out, const GcmAead&) { out << "{}"; }

} // namespace gocpp

#endif // GOCPP_AES_HPP

#endif // GOCPP_STD_CRYPTO_AES_AES_HPP
