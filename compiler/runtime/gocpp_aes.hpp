#ifndef GOCPP_AES_HPP
#define GOCPP_AES_HPP

#include <cstdint>
#include <limits>

// crypto/aes and crypto/cipher support.
//
// go models these as interfaces (cipher.Block, cipher.BlockMode,
// cipher.Stream, cipher.AEAD), but the only block cipher in the supported
// subset is AES. the runtime therefore spells each interface as a concrete
// value: AesBlock for a key schedule, CbcMode / CipherStream for the
// stateful modes, and GcmAead for Galois/Counter Mode. the stateful modes own
// a shared_ptr, so copying the value shares the same running state exactly
// like copying the Go interface copies the same underlying pointer.
//
// aes is implemented directly from FIPS-197 with the standard s-boxes and a
// byte-wise key schedule. gcm follows NIST SP 800-38D and the reference Go
// implementation: H = E(K, 0^128), J0 from the nonce, tag = GHASH(aad, ct)
// xor E(K, J0), and a 32-bit wrapping counter for the payload.

namespace gocpp {

// --------------------------------------------------------------- aes tables

inline const std::uint8_t aes_sbox[256] = {
    0x63, 0x7c, 0x77, 0x7b, 0xf2, 0x6b, 0x6f, 0xc5, 0x30, 0x01, 0x67, 0x2b,
    0xfe, 0xd7, 0xab, 0x76, 0xca, 0x82, 0xc9, 0x7d, 0xfa, 0x59, 0x47, 0xf0,
    0xad, 0xd4, 0xa2, 0xaf, 0x9c, 0xa4, 0x72, 0xc0, 0xb7, 0xfd, 0x93, 0x26,
    0x36, 0x3f, 0xf7, 0xcc, 0x34, 0xa5, 0xe5, 0xf1, 0x71, 0xd8, 0x31, 0x15,
    0x04, 0xc7, 0x23, 0xc3, 0x18, 0x96, 0x05, 0x9a, 0x07, 0x12, 0x80, 0xe2,
    0xeb, 0x27, 0xb2, 0x75, 0x09, 0x83, 0x2c, 0x1a, 0x1b, 0x6e, 0x5a, 0xa0,
    0x52, 0x3b, 0xd6, 0xb3, 0x29, 0xe3, 0x2f, 0x84, 0x53, 0xd1, 0x00, 0xed,
    0x20, 0xfc, 0xb1, 0x5b, 0x6a, 0xcb, 0xbe, 0x39, 0x4a, 0x4c, 0x58, 0xcf,
    0xd0, 0xef, 0xaa, 0xfb, 0x43, 0x4d, 0x33, 0x85, 0x45, 0xf9, 0x02, 0x7f,
    0x50, 0x3c, 0x9f, 0xa8, 0x51, 0xa3, 0x40, 0x8f, 0x92, 0x9d, 0x38, 0xf5,
    0xbc, 0xb6, 0xda, 0x21, 0x10, 0xff, 0xf3, 0xd2, 0xcd, 0x0c, 0x13, 0xec,
    0x5f, 0x97, 0x44, 0x17, 0xc4, 0xa7, 0x7e, 0x3d, 0x64, 0x5d, 0x19, 0x73,
    0x60, 0x81, 0x4f, 0xdc, 0x22, 0x2a, 0x90, 0x88, 0x46, 0xee, 0xb8, 0x14,
    0xde, 0x5e, 0x0b, 0xdb, 0xe0, 0x32, 0x3a, 0x0a, 0x49, 0x06, 0x24, 0x5c,
    0xc2, 0xd3, 0xac, 0x62, 0x91, 0x95, 0xe4, 0x79, 0xe7, 0xc8, 0x37, 0x6d,
    0x8d, 0xd5, 0x4e, 0xa9, 0x6c, 0x56, 0xf4, 0xea, 0x65, 0x7a, 0xae, 0x08,
    0xba, 0x78, 0x25, 0x2e, 0x1c, 0xa6, 0xb4, 0xc6, 0xe8, 0xdd, 0x74, 0x1f,
    0x4b, 0xbd, 0x8b, 0x8a, 0x70, 0x3e, 0xb5, 0x66, 0x48, 0x03, 0xf6, 0x0e,
    0x61, 0x35, 0x57, 0xb9, 0x86, 0xc1, 0x1d, 0x9e, 0xe1, 0xf8, 0x98, 0x11,
    0x69, 0xd9, 0x8e, 0x94, 0x9b, 0x1e, 0x87, 0xe9, 0xce, 0x55, 0x28, 0xdf,
    0x8c, 0xa1, 0x89, 0x0d, 0xbf, 0xe6, 0x42, 0x68, 0x41, 0x99, 0x2d, 0x0f,
    0xb0, 0x54, 0xbb, 0x16};

inline const std::uint8_t aes_inv_sbox[256] = {
    0x52, 0x09, 0x6a, 0xd5, 0x30, 0x36, 0xa5, 0x38, 0xbf, 0x40, 0xa3, 0x9e,
    0x81, 0xf3, 0xd7, 0xfb, 0x7c, 0xe3, 0x39, 0x82, 0x9b, 0x2f, 0xff, 0x87,
    0x34, 0x8e, 0x43, 0x44, 0xc4, 0xde, 0xe9, 0xcb, 0x54, 0x7b, 0x94, 0x32,
    0xa6, 0xc2, 0x23, 0x3d, 0xee, 0x4c, 0x95, 0x0b, 0x42, 0xfa, 0xc3, 0x4e,
    0x08, 0x2e, 0xa1, 0x66, 0x28, 0xd9, 0x24, 0xb2, 0x76, 0x5b, 0xa2, 0x49,
    0x6d, 0x8b, 0xd1, 0x25, 0x72, 0xf8, 0xf6, 0x64, 0x86, 0x68, 0x98, 0x16,
    0xd4, 0xa4, 0x5c, 0xcc, 0x5d, 0x65, 0xb6, 0x92, 0x6c, 0x70, 0x48, 0x50,
    0xfd, 0xed, 0xb9, 0xda, 0x5e, 0x15, 0x46, 0x57, 0xa7, 0x8d, 0x9d, 0x84,
    0x90, 0xd8, 0xab, 0x00, 0x8c, 0xbc, 0xd3, 0x0a, 0xf7, 0xe4, 0x58, 0x05,
    0xb8, 0xb3, 0x45, 0x06, 0xd0, 0x2c, 0x1e, 0x8f, 0xca, 0x3f, 0x0f, 0x02,
    0xc1, 0xaf, 0xbd, 0x03, 0x01, 0x13, 0x8a, 0x6b, 0x3a, 0x91, 0x11, 0x41,
    0x4f, 0x67, 0xdc, 0xea, 0x97, 0xf2, 0xcf, 0xce, 0xf0, 0xb4, 0xe6, 0x73,
    0x96, 0xac, 0x74, 0x22, 0xe7, 0xad, 0x35, 0x85, 0xe2, 0xf9, 0x37, 0xe8,
    0x1c, 0x75, 0xdf, 0x6e, 0x47, 0xf1, 0x1a, 0x71, 0x1d, 0x29, 0xc5, 0x89,
    0x6f, 0xb7, 0x62, 0x0e, 0xaa, 0x18, 0xbe, 0x1b, 0xfc, 0x56, 0x3e, 0x4b,
    0xc6, 0xd2, 0x79, 0x20, 0x9a, 0xdb, 0xc0, 0xfe, 0x78, 0xcd, 0x5a, 0xf4,
    0x1f, 0xdd, 0xa8, 0x33, 0x88, 0x07, 0xc7, 0x31, 0xb1, 0x12, 0x10, 0x59,
    0x27, 0x80, 0xec, 0x5f, 0x60, 0x51, 0x7f, 0xa9, 0x19, 0xb5, 0x4a, 0x0d,
    0x2d, 0xe5, 0x7a, 0x9f, 0x93, 0xc9, 0x9c, 0xef, 0xa0, 0xe0, 0x3b, 0x4d,
    0xae, 0x2a, 0xf5, 0xb0, 0xc8, 0xeb, 0xbb, 0x3c, 0x83, 0x53, 0x99, 0x61,
    0x17, 0x2b, 0x04, 0x7e, 0xba, 0x77, 0xd6, 0x26, 0xe1, 0x69, 0x14, 0x63,
    0x55, 0x21, 0x0c, 0x7d};

// --------------------------------------------------------------- aes cipher

struct AesBlock {
    std::uint8_t rk[240] = {};
    int rounds = 0;

    AesBlock() = default;
    // a nil cipher.Block has no key schedule; the zero value stands in for it.
    AesBlock(std::nullptr_t) {}
    AesBlock& operator=(std::nullptr_t) {
        std::memset(rk, 0, sizeof(rk));
        rounds = 0;
        return *this;
    }
};

inline std::uint8_t aes_xtime(std::uint8_t x) {
    return static_cast<std::uint8_t>((x << 1) ^ ((x >> 7) * 0x1b));
}

inline std::uint8_t aes_mul(std::uint8_t a, std::uint8_t b) {
    std::uint8_t p = 0;
    int i = 0;
    while (i < 8) {
        if ((b & 1) != 0) {
            p = static_cast<std::uint8_t>(p ^ a);
        }
        a = aes_xtime(a);
        b = static_cast<std::uint8_t>(b >> 1);
        i += 1;
    }
    return p;
}

inline void aes_expand_key(AesBlock& b, const std::uint8_t* key, int nk) {
    const int nr = nk + 6;
    b.rounds = nr;
    int i = 0;
    while (i < 4 * nk) {
        b.rk[i] = key[i];
        i += 1;
    }
    std::uint8_t rcon = 1;
    i = nk;
    while (i < 4 * (nr + 1)) {
        std::uint8_t t[4];
        int j = 0;
        while (j < 4) {
            t[j] = b.rk[4 * (i - 1) + j];
            j += 1;
        }
        if (i % nk == 0) {
            const std::uint8_t t0 = t[0];
            t[0] = static_cast<std::uint8_t>(aes_sbox[t[1]] ^ rcon);
            t[1] = aes_sbox[t[2]];
            t[2] = aes_sbox[t[3]];
            t[3] = aes_sbox[t0];
            rcon = aes_xtime(rcon);
        } else if (nk > 6 && i % nk == 4) {
            j = 0;
            while (j < 4) {
                t[j] = aes_sbox[t[j]];
                j += 1;
            }
        }
        j = 0;
        while (j < 4) {
            b.rk[4 * i + j] = static_cast<std::uint8_t>(
                b.rk[4 * (i - nk) + j] ^ t[j]);
            j += 1;
        }
        i += 1;
    }
}

inline void aes_encrypt_block(const AesBlock& b, std::uint8_t* out,
                              const std::uint8_t* in) {
    std::uint8_t s[16];
    int i = 0;
    while (i < 16) {
        s[i] = static_cast<std::uint8_t>(in[i] ^ b.rk[i]);
        i += 1;
    }
    int round = 1;
    while (round <= b.rounds) {
        std::uint8_t t[16];
        int c = 0;
        while (c < 4) {
            int r = 0;
            while (r < 4) {
                t[4 * c + r] = aes_sbox[s[4 * ((c + r) % 4) + r]];
                r += 1;
            }
            c += 1;
        }
        if (round != b.rounds) {
            c = 0;
            while (c < 4) {
                const std::uint8_t a0 = t[4 * c];
                const std::uint8_t a1 = t[4 * c + 1];
                const std::uint8_t a2 = t[4 * c + 2];
                const std::uint8_t a3 = t[4 * c + 3];
                const std::uint8_t x = static_cast<std::uint8_t>(
                    a0 ^ a1 ^ a2 ^ a3);
                s[4 * c] = static_cast<std::uint8_t>(
                    a0 ^ x ^ aes_xtime(static_cast<std::uint8_t>(a0 ^ a1)));
                s[4 * c + 1] = static_cast<std::uint8_t>(
                    a1 ^ x ^ aes_xtime(static_cast<std::uint8_t>(a1 ^ a2)));
                s[4 * c + 2] = static_cast<std::uint8_t>(
                    a2 ^ x ^ aes_xtime(static_cast<std::uint8_t>(a2 ^ a3)));
                s[4 * c + 3] = static_cast<std::uint8_t>(
                    a3 ^ x ^ aes_xtime(static_cast<std::uint8_t>(a3 ^ a0)));
                c += 1;
            }
        } else {
            i = 0;
            while (i < 16) {
                s[i] = t[i];
                i += 1;
            }
        }
        const int base = 16 * round;
        i = 0;
        while (i < 16) {
            s[i] = static_cast<std::uint8_t>(s[i] ^ b.rk[base + i]);
            i += 1;
        }
        round += 1;
    }
    i = 0;
    while (i < 16) {
        out[i] = s[i];
        i += 1;
    }
}

inline void aes_decrypt_block(const AesBlock& b, std::uint8_t* out,
                              const std::uint8_t* in) {
    std::uint8_t s[16];
    int i = 0;
    int base = 16 * b.rounds;
    while (i < 16) {
        s[i] = static_cast<std::uint8_t>(in[i] ^ b.rk[base + i]);
        i += 1;
    }
    int round = b.rounds - 1;
    while (round >= 0) {
        std::uint8_t t[16];
        int c = 0;
        while (c < 4) {
            int r = 0;
            while (r < 4) {
                t[4 * c + r] = aes_inv_sbox[s[4 * ((c - r + 4) % 4) + r]];
                r += 1;
            }
            c += 1;
        }
        i = 0;
        while (i < 16) {
            s[i] = t[i];
            i += 1;
        }
        base = 16 * round;
        i = 0;
        while (i < 16) {
            s[i] = static_cast<std::uint8_t>(s[i] ^ b.rk[base + i]);
            i += 1;
        }
        if (round > 0) {
            c = 0;
            while (c < 4) {
                const std::uint8_t a0 = s[4 * c];
                const std::uint8_t a1 = s[4 * c + 1];
                const std::uint8_t a2 = s[4 * c + 2];
                const std::uint8_t a3 = s[4 * c + 3];
                s[4 * c] = static_cast<std::uint8_t>(
                    aes_mul(a0, 14) ^ aes_mul(a1, 11) ^ aes_mul(a2, 13)
                    ^ aes_mul(a3, 9));
                s[4 * c + 1] = static_cast<std::uint8_t>(
                    aes_mul(a0, 9) ^ aes_mul(a1, 14) ^ aes_mul(a2, 11)
                    ^ aes_mul(a3, 13));
                s[4 * c + 2] = static_cast<std::uint8_t>(
                    aes_mul(a0, 13) ^ aes_mul(a1, 9) ^ aes_mul(a2, 14)
                    ^ aes_mul(a3, 11));
                s[4 * c + 3] = static_cast<std::uint8_t>(
                    aes_mul(a0, 11) ^ aes_mul(a1, 13) ^ aes_mul(a2, 9)
                    ^ aes_mul(a3, 14));
                c += 1;
            }
        }
        round -= 1;
    }
    i = 0;
    while (i < 16) {
        out[i] = s[i];
        i += 1;
    }
}

inline std::tuple<AesBlock, Error> aes_new_cipher(Slice<std::uint8_t> key) {
    const int n = static_cast<int>(key.len);
    if (n != 16 && n != 24 && n != 32) {
        return std::make_tuple(
            AesBlock{},
            new_error("crypto/aes: invalid key size " + std::to_string(n)));
    }
    AesBlock b;
    aes_expand_key(b, key.buf->data() + key.off, n / 4);
    return std::make_tuple(b, Error{});
}

inline void cipher_block_encrypt(AesBlock b, Slice<std::uint8_t> dst,
                                 Slice<std::uint8_t> src) {
    if (b.rounds == 0) {
        panic("runtime error: invalid memory address or nil pointer dereference");
    }
    if (src.len < 16) {
        panic("crypto/aes: input not full block");
    }
    if (dst.len < 16) {
        panic("crypto/aes: output not full block");
    }
    aes_encrypt_block(b, dst.buf->data() + dst.off,
                      src.buf->data() + src.off);
}

inline void cipher_block_decrypt(AesBlock b, Slice<std::uint8_t> dst,
                                 Slice<std::uint8_t> src) {
    if (b.rounds == 0) {
        panic("runtime error: invalid memory address or nil pointer dereference");
    }
    if (src.len < 16) {
        panic("crypto/aes: input not full block");
    }
    if (dst.len < 16) {
        panic("crypto/aes: output not full block");
    }
    aes_decrypt_block(b, dst.buf->data() + dst.off,
                      src.buf->data() + src.off);
}

inline int cipher_block_block_size(AesBlock b) {
    if (b.rounds == 0) {
        panic("runtime error: invalid memory address or nil pointer dereference");
    }
    return 16;
}

// ------------------------------------------------------------ cbc block mode

struct CbcState {
    AesBlock block;
    std::uint8_t iv[16] = {};
    bool decrypt = false;
};

struct CbcMode {
    std::shared_ptr<CbcState> st;

    CbcMode() = default;
    CbcMode(std::shared_ptr<CbcState> s) : st(std::move(s)) {}
    CbcMode(std::nullptr_t) {}
    CbcMode& operator=(std::nullptr_t) {
        st.reset();
        return *this;
    }
};

inline CbcMode cipher_new_cbc_encrypter(AesBlock b, Slice<std::uint8_t> iv) {
    if (iv.len != 16) {
        panic("cipher.NewCBCEncrypter: IV length must equal block size");
    }
    auto st = std::make_shared<CbcState>();
    st->block = b;
    st->decrypt = false;
    std::memcpy(st->iv, iv.buf->data() + iv.off, 16);
    return CbcMode{st};
}

inline CbcMode cipher_new_cbc_decrypter(AesBlock b, Slice<std::uint8_t> iv) {
    if (iv.len != 16) {
        panic("cipher.NewCBCDecrypter: IV length must equal block size");
    }
    auto st = std::make_shared<CbcState>();
    st->block = b;
    st->decrypt = true;
    std::memcpy(st->iv, iv.buf->data() + iv.off, 16);
    return CbcMode{st};
}

inline int cipher_mode_block_size(CbcMode m) {
    if (m.st == nullptr) {
        panic("runtime error: invalid memory address or nil pointer dereference");
    }
    return 16;
}

inline void cipher_mode_crypt_blocks(CbcMode m, Slice<std::uint8_t> dst,
                                     Slice<std::uint8_t> src) {
    if (m.st == nullptr) {
        panic("runtime error: invalid memory address or nil pointer dereference");
    }
    if (src.len % 16 != 0) {
        panic("crypto/cipher: input not full blocks");
    }
    if (dst.len < src.len) {
        panic("crypto/cipher: output smaller than input");
    }
    CbcState& st = *m.st;
    // a nil slice is a valid empty slice in go; never touch buf in that case.
    std::uint8_t* dp = dst.buf == nullptr ? nullptr : dst.buf->data() + dst.off;
    const std::uint8_t* sp = src.buf == nullptr
        ? nullptr : src.buf->data() + src.off;
    std::size_t i = 0;
    if (st.decrypt) {
        while (i < src.len) {
            std::uint8_t c[16];
            std::memcpy(c, sp + i, 16);
            std::uint8_t p[16];
            aes_decrypt_block(st.block, p, c);
            int j = 0;
            while (j < 16) {
                dp[i + j] = static_cast<std::uint8_t>(p[j] ^ st.iv[j]);
                st.iv[j] = c[j];
                j += 1;
            }
            i += 16;
        }
    } else {
        while (i < src.len) {
            std::uint8_t x[16];
            int j = 0;
            while (j < 16) {
                x[j] = static_cast<std::uint8_t>(sp[i + j] ^ st.iv[j]);
                j += 1;
            }
            aes_encrypt_block(st.block, st.iv, x);
            std::memcpy(dp + i, st.iv, 16);
            i += 16;
        }
    }
}

// --------------------------------------------------------- ctr/ofb/cfb modes

struct CipherStreamState {
    AesBlock block;
    std::uint8_t state[16] = {};
    std::uint8_t ks[16] = {};
    int used = 16;
    // 0 = ctr, 1 = ofb, 2 = cfb encrypt, 3 = cfb decrypt.
    int kind = 0;
};

struct CipherStream {
    std::shared_ptr<CipherStreamState> st;

    CipherStream() = default;
    CipherStream(std::shared_ptr<CipherStreamState> s) : st(std::move(s)) {}
    CipherStream(std::nullptr_t) {}
    CipherStream& operator=(std::nullptr_t) {
        st.reset();
        return *this;
    }
};

inline void cipher_inc_be(std::uint8_t* p, int n) {
    int i = n - 1;
    while (i >= 0) {
        p[i] = static_cast<std::uint8_t>(p[i] + 1);
        if (p[i] != 0) {
            break;
        }
        i -= 1;
    }
}

inline CipherStream cipher_stream_new(AesBlock b, Slice<std::uint8_t> iv,
                                      int kind) {
    auto st = std::make_shared<CipherStreamState>();
    st->block = b;
    st->kind = kind;
    st->used = 16;
    std::memcpy(st->state, iv.buf->data() + iv.off, 16);
    return CipherStream{st};
}

inline CipherStream cipher_new_ctr(AesBlock b, Slice<std::uint8_t> iv) {
    if (iv.len != 16) {
        // go's cipher.NewCTR fast-paths *aes.Block into aes.NewCTR, which
        // reports the shorter message.
        panic("bad IV length");
    }
    return cipher_stream_new(b, iv, 0);
}

inline CipherStream cipher_new_ofb(AesBlock b, Slice<std::uint8_t> iv) {
    if (iv.len != 16) {
        panic("cipher.NewOFB: IV length must equal block size");
    }
    return cipher_stream_new(b, iv, 1);
}

inline CipherStream cipher_new_cfb_encrypter(AesBlock b,
                                             Slice<std::uint8_t> iv) {
    if (iv.len != 16) {
        panic("cipher.newCFB: IV length must equal block size");
    }
    return cipher_stream_new(b, iv, 2);
}

inline CipherStream cipher_new_cfb_decrypter(AesBlock b,
                                             Slice<std::uint8_t> iv) {
    if (iv.len != 16) {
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
    // a nil slice is a valid empty slice in go; never touch buf in that case.
    std::uint8_t* dp = dst.buf == nullptr ? nullptr : dst.buf->data() + dst.off;
    const std::uint8_t* sp = src.buf == nullptr
        ? nullptr : src.buf->data() + src.off;
    if (dst.len < src.len) {
        // go's aes CTR path reports its own message, while the generic
        // ofb/cfb streams use the cipher package text.
        if (st.kind == 0) {
            panic("crypto/aes: len(dst) < len(src)");
        }
        panic("crypto/cipher: output smaller than input");
    }
    std::size_t i = 0;
    while (i < src.len) {
        if (st.used >= 16) {
            if (st.kind == 0) {
                aes_encrypt_block(st.block, st.ks, st.state);
                cipher_inc_be(st.state, 16);
            } else if (st.kind == 1) {
                aes_encrypt_block(st.block, st.state, st.state);
                std::memcpy(st.ks, st.state, 16);
            } else {
                aes_encrypt_block(st.block, st.ks, st.state);
            }
            st.used = 0;
        }
        const std::uint8_t c = sp[i];
        const std::uint8_t o = static_cast<std::uint8_t>(c ^ st.ks[st.used]);
        dp[i] = o;
        if (st.kind == 2) {
            st.state[st.used] = o;
        } else if (st.kind == 3) {
            st.state[st.used] = c;
        }
        st.used += 1;
        i += 1;
    }
}

// ---------------------------------------------------------------------- gcm

struct GcmAead {
    AesBlock block;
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
    int i = 0;
    while (i < 8) {
        v = (v << 8) | p[i];
        i += 1;
    }
    return v;
}

inline void gcm_put_be64(std::uint8_t* p, std::uint64_t v) {
    int i = 7;
    while (i >= 0) {
        p[i] = static_cast<std::uint8_t>(v & 0xff);
        v >>= 8;
        i -= 1;
    }
}

inline GcmField gcm_mul(GcmField x, GcmField y) {
    GcmField z;
    GcmField v = y;
    int i = 0;
    while (i < 128) {
        std::uint64_t bit;
        if (i < 64) {
            bit = (x.hi >> (63 - i)) & 1;
        } else {
            bit = (x.lo >> (127 - i)) & 1;
        }
        if (bit != 0) {
            z.hi ^= v.hi;
            z.lo ^= v.lo;
        }
        const std::uint64_t lsb = v.lo & 1;
        v.lo = (v.lo >> 1) | ((v.hi & 1) << 63);
        v.hi >>= 1;
        if (lsb != 0) {
            v.hi ^= 0xE100000000000000ULL;
        }
        i += 1;
    }
    return z;
}

inline void gcm_ghash_update(GcmField& y, GcmField h,
                             const std::uint8_t* data, std::size_t n) {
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

inline void gcm_ctr_crypt(const AesBlock& b, std::uint8_t* ctr,
                          const std::uint8_t* src, std::uint8_t* dst,
                          std::size_t n) {
    std::size_t i = 0;
    while (i < n) {
        std::uint8_t mask[16];
        aes_encrypt_block(b, mask, ctr);
        gcm_inc32(ctr);
        std::size_t j = 0;
        while (j < 16 && i < n) {
            dst[i] = static_cast<std::uint8_t>(src[i] ^ mask[j]);
            i += 1;
            j += 1;
        }
    }
}

// derive J0 from the nonce. a 96-bit nonce uses the nonce followed by a
// 32-bit counter starting at one; any other size is hashed through GHASH.
inline void gcm_derive_counter(const AesBlock& b, const std::uint8_t* nonce,
                               std::size_t n, std::uint8_t* counter) {
    if (n == 12) {
        std::memcpy(counter, nonce, 12);
        counter[12] = 0;
        counter[13] = 0;
        counter[14] = 0;
        counter[15] = 1;
        return;
    }
    std::uint8_t hb[16];
    std::uint8_t zero[16] = {};
    aes_encrypt_block(b, hb, zero);
    GcmField h{gcm_be64(hb), gcm_be64(hb + 8)};
    GcmField y;
    gcm_ghash_update(y, h, nonce, n);
    std::uint8_t lenblock[16] = {};
    gcm_put_be64(lenblock + 8, static_cast<std::uint64_t>(n) * 8);
    y.hi ^= gcm_be64(lenblock);
    y.lo ^= gcm_be64(lenblock + 8);
    y = gcm_mul(y, h);
    gcm_put_be64(counter, y.hi);
    gcm_put_be64(counter + 8, y.lo);
}

// compute the tag over aad and ciphertext, then xor it with the encrypted J0.
inline void gcm_auth(const AesBlock& b, const std::uint8_t* tag_mask,
                     const std::uint8_t* ct, std::size_t ct_len,
                     const std::uint8_t* aad, std::size_t aad_len,
                     std::uint8_t* out) {
    std::uint8_t hb[16];
    std::uint8_t zero[16] = {};
    aes_encrypt_block(b, hb, zero);
    GcmField h{gcm_be64(hb), gcm_be64(hb + 8)};
    GcmField y;
    gcm_ghash_update(y, h, aad, aad_len);
    gcm_ghash_update(y, h, ct, ct_len);
    std::uint8_t lenblock[16] = {};
    gcm_put_be64(lenblock, static_cast<std::uint64_t>(aad_len) * 8);
    gcm_put_be64(lenblock + 8, static_cast<std::uint64_t>(ct_len) * 8);
    y.hi ^= gcm_be64(lenblock);
    y.lo ^= gcm_be64(lenblock + 8);
    y = gcm_mul(y, h);
    std::uint8_t s[16];
    gcm_put_be64(s, y.hi);
    gcm_put_be64(s + 8, y.lo);
    int i = 0;
    while (i < 16) {
        out[i] = static_cast<std::uint8_t>(s[i] ^ tag_mask[i]);
        i += 1;
    }
}

inline std::tuple<GcmAead, Error> cipher_gcm_new(AesBlock b,
                                                 std::int64_t nonce_size,
                                                 std::int64_t tag_size) {
    if (tag_size < 12 || tag_size > 16) {
        return std::make_tuple(
            GcmAead{},
            new_error("cipher: incorrect tag size given to GCM"));
    }
    if (nonce_size <= 0
        || nonce_size
            > static_cast<std::int64_t>(std::numeric_limits<int>::max())) {
        return std::make_tuple(
            GcmAead{},
            new_error("cipher: the nonce can't have zero length"));
    }
    GcmAead g;
    g.block = b;
    g.nonce_size = static_cast<int>(nonce_size);
    g.tag_size = static_cast<int>(tag_size);
    return std::make_tuple(g, Error{});
}

inline std::tuple<GcmAead, Error> cipher_new_gcm(AesBlock b) {
    return cipher_gcm_new(b, std::int64_t(12), std::int64_t(16));
}

inline std::tuple<GcmAead, Error> cipher_new_gcm_nonce(AesBlock b,
                                                       std::int64_t size) {
    return cipher_gcm_new(b, size, std::int64_t(16));
}

inline std::tuple<GcmAead, Error> cipher_new_gcm_tag(AesBlock b,
                                                     std::int64_t size) {
    return cipher_gcm_new(b, std::int64_t(12), size);
}

inline int cipher_aead_nonce_size(GcmAead g) {
    if (g.block.rounds == 0) {
        panic("runtime error: invalid memory address or nil pointer dereference");
    }
    return g.nonce_size;
}

inline int cipher_aead_overhead(GcmAead g) {
    if (g.block.rounds == 0) {
        panic("runtime error: invalid memory address or nil pointer dereference");
    }
    return g.tag_size;
}

inline Slice<std::uint8_t> cipher_aead_seal(GcmAead g,
                                            Slice<std::uint8_t> dst,
                                            Slice<std::uint8_t> nonce,
                                            Slice<std::uint8_t> plaintext,
                                            Slice<std::uint8_t> aad) {
    if (g.block.rounds == 0) {
        panic("runtime error: invalid memory address or nil pointer dereference");
    }
    if (nonce.len != static_cast<std::size_t>(g.nonce_size)) {
        panic("crypto/cipher: incorrect nonce length given to GCM");
    }
    const std::uint8_t* np = nonce.buf->data() + nonce.off;
    const std::uint8_t* pp = plaintext.len == 0
        ? nullptr
        : plaintext.buf->data() + plaintext.off;
    const std::uint8_t* ap = aad.len == 0 ? nullptr : aad.buf->data() + aad.off;

    std::uint8_t counter[16];
    gcm_derive_counter(g.block, np, nonce.len, counter);
    std::uint8_t tag_mask[16];
    aes_encrypt_block(g.block, tag_mask, counter);
    gcm_inc32(counter);

    std::vector<std::uint8_t> ct(plaintext.len);
    gcm_ctr_crypt(g.block, counter, pp, ct.data(), plaintext.len);

    std::uint8_t tag[16];
    gcm_auth(g.block, tag_mask, ct.data(), ct.size(), ap, aad.len, tag);

    Slice<std::uint8_t> out = dst;
    slice_grow(out, plaintext.len + static_cast<std::size_t>(g.tag_size));
    std::uint8_t* op = out.buf->data() + out.off + out.len;
    if (plaintext.len > 0) {
        std::memcpy(op, ct.data(), plaintext.len);
    }
    std::memcpy(op + plaintext.len, tag, static_cast<std::size_t>(g.tag_size));
    out.len += plaintext.len + static_cast<std::size_t>(g.tag_size);
    return out;
}

inline std::tuple<Slice<std::uint8_t>, Error> cipher_aead_open(
    GcmAead g, Slice<std::uint8_t> dst, Slice<std::uint8_t> nonce,
    Slice<std::uint8_t> ciphertext, Slice<std::uint8_t> aad) {
    if (g.block.rounds == 0) {
        panic("runtime error: invalid memory address or nil pointer dereference");
    }
    if (nonce.len != static_cast<std::size_t>(g.nonce_size)) {
        panic("crypto/cipher: incorrect nonce length given to GCM");
    }
    if (ciphertext.len < static_cast<std::size_t>(g.tag_size)) {
        return std::make_tuple(Slice<std::uint8_t>(nullptr),
                               new_error("cipher: message authentication "
                                         "failed"));
    }
    const std::size_t ct_len = ciphertext.len - g.tag_size;
    const std::uint8_t* cp = ciphertext.buf->data() + ciphertext.off;
    const std::uint8_t* np = nonce.buf->data() + nonce.off;
    const std::uint8_t* ap = aad.len == 0 ? nullptr : aad.buf->data() + aad.off;

    std::uint8_t counter[16];
    gcm_derive_counter(g.block, np, nonce.len, counter);
    std::uint8_t tag_mask[16];
    aes_encrypt_block(g.block, tag_mask, counter);
    gcm_inc32(counter);

    std::uint8_t expected[16];
    gcm_auth(g.block, tag_mask, cp, ct_len, ap, aad.len, expected);

    std::uint8_t diff = 0;
    std::size_t i = 0;
    while (i < static_cast<std::size_t>(g.tag_size)) {
        diff = static_cast<std::uint8_t>(diff | (expected[i] ^ cp[ct_len + i]));
        i += 1;
    }
    if (diff != 0) {
        return std::make_tuple(Slice<std::uint8_t>(nullptr),
                               new_error("cipher: message authentication "
                                         "failed"));
    }

    Slice<std::uint8_t> out = dst;
    slice_grow(out, ct_len);
    std::uint8_t* op = out.buf->data() + out.off + out.len;
    gcm_ctr_crypt(g.block, counter, cp, op, ct_len);
    out.len += ct_len;
    return std::make_tuple(out, Error{});
}

// the cipher handles are opaque in go as well; printing them is not a
// meaningful operation, so they format as an empty value to keep struct
// printing well-formed.
inline void write_value(std::ostream& out, const AesBlock&) {
    out << "{}";
}

inline void write_value(std::ostream& out, const CbcMode&) {
    out << "{}";
}

inline void write_value(std::ostream& out, const CipherStream&) {
    out << "{}";
}

inline void write_value(std::ostream& out, const GcmAead&) {
    out << "{}";
}

} // namespace gocpp

#endif // GOCPP_AES_HPP
