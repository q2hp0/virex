#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <random>
#include <string>
#include <tuple>
#include <vector>

namespace gocpp {

struct MapHashSeed {
    std::uint64_t s = 0;
};

inline bool operator==(const MapHashSeed& a, const MapHashSeed& b) { return a.s == b.s; }
inline bool operator!=(const MapHashSeed& a, const MapHashSeed& b) { return !(a == b); }

struct MapHash {
    std::uint64_t seed = 0;
    std::uint64_t state = 0;
    std::vector<std::uint8_t> buf;
};

inline std::uint64_t maphash_mix(std::uint64_t x) {
    // splitmix64-style mixing for deterministic, well-distributed values.
    x += 0x9e3779b97f4a7c15ULL;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}

inline std::uint64_t maphash_rand64() {
    static thread_local std::mt19937_64 rng{std::random_device{}()};
    return rng();
}

inline MapHashSeed maphash_make_seed() {
    std::uint64_t s = 0;
    while (s == 0) s = maphash_rand64();
    return MapHashSeed{s};
}

inline void maphash_init_hash(MapHash* h) {
    if (h == nullptr) return;
    if (h->seed == 0) h->seed = maphash_make_seed().s;
    h->state = maphash_mix(h->seed);
    h->buf.clear();
}

inline void maphash_reset(MapHash* h) {
    if (h == nullptr) return;
    maphash_init_hash(h);
}

inline MapHashSeed maphash_seed(MapHash* h) {
    if (h == nullptr) return MapHashSeed{0};
    if (h->seed == 0) h->seed = maphash_make_seed().s;
    return MapHashSeed{h->seed};
}

inline void maphash_set_seed(MapHash* h, MapHashSeed s) {
    if (h == nullptr) return;
    h->seed = s.s;
    if (h->seed == 0) h->seed = maphash_make_seed().s;
    h->state = maphash_mix(h->seed);
    h->buf.clear();
}

inline std::uint64_t maphash_hash_bytes(std::uint64_t seed, const std::uint8_t* data, std::size_t len) {
    if (seed == 0) seed = 1;
    std::uint64_t h = maphash_mix(seed ^ 0x243f6a8885a308d3ULL ^ (std::uint64_t)len);
    std::size_t i = 0;
    while (i + 8 <= len) {
        std::uint64_t w = 0;
        std::memcpy(&w, data + i, 8);
        h ^= maphash_mix(w);
        h = maphash_mix(h);
        i += 8;
    }
    std::uint64_t tail = 0;
    std::size_t rem = len - i;
    for (std::size_t j = 0; j < rem; ++j) {
        tail |= (std::uint64_t)data[i + j] << (8 * j);
    }
    if (rem > 0) {
        h ^= maphash_mix(tail ^ (rem * 0x100000001b3ULL));
        h = maphash_mix(h);
    }
    return h;
}

inline std::uint64_t maphash_bytes(MapHashSeed seed, const Slice<std::uint8_t>& b) {
    if (b.len <= 0) return maphash_hash_bytes(seed.s, nullptr, 0);
    return maphash_hash_bytes(seed.s, b.buf->data() + b.off, (std::size_t)b.len);
}

inline std::uint64_t maphash_string(MapHashSeed seed, const std::string& s) {
    return maphash_hash_bytes(seed.s, reinterpret_cast<const std::uint8_t*>(s.data()), s.size());
}

inline std::tuple<std::int64_t, Error> maphash_write(MapHash* h, const Slice<std::uint8_t>& b) {
    if (h == nullptr) return std::make_tuple(std::int64_t(0), new_error("file already closed"));
    if (h->seed == 0) maphash_init_hash(h);
    if (b.len > 0) {
        const std::uint8_t* p = b.buf->data() + b.off;
        h->buf.insert(h->buf.end(), p, p + b.len);
    }
    return std::make_tuple((std::int64_t)(b.len > 0 ? b.len : 0), Error{});
}

inline std::tuple<std::int64_t, Error> maphash_write_string(MapHash* h, const std::string& s) {
    if (h == nullptr) return std::make_tuple(std::int64_t(0), new_error("file already closed"));
    if (h->seed == 0) maphash_init_hash(h);
    h->buf.insert(h->buf.end(), s.begin(), s.end());
    return std::make_tuple((std::int64_t)s.size(), Error{});
}

inline Error maphash_write_byte(MapHash* h, std::uint8_t c) {
    if (h == nullptr) return new_error("file already closed");
    if (h->seed == 0) maphash_init_hash(h);
    h->buf.push_back(c);
    return Error{};
}

inline std::uint64_t maphash_sum64(MapHash* h) {
    if (h == nullptr) return 0;
    if (h->seed == 0) maphash_init_hash(h);
    return maphash_hash_bytes(h->seed, h->buf.data(), h->buf.size());
}

inline Slice<std::uint8_t> maphash_sum(MapHash* h, const Slice<std::uint8_t>& b) {
    std::uint64_t v = maphash_sum64(h);
    std::size_t extra = b.len > 0 ? (std::size_t)b.len : 0;
    auto out = std::make_shared<std::vector<std::uint8_t>>(extra + 8);
    if (extra > 0) {
        std::memcpy(out->data(), b.buf->data() + b.off, extra);
    }
    for (int i = 0; i < 8; ++i) {
        (*out)[extra + i] = (std::uint8_t)(v >> (8 * i)); // little-endian
    }
    return Slice<std::uint8_t>(out, 0, out->size(), out->size());
}

inline std::int64_t maphash_block_size(MapHash* /*h*/) { return 128; }
inline std::int64_t maphash_size(MapHash* /*h*/) { return 8; }

// value/reference overloads for direct method emission on variables
inline void maphash_reset(MapHash& h) { maphash_reset(&h); }
inline MapHashSeed maphash_seed(MapHash& h) { return maphash_seed(&h); }
inline void maphash_set_seed(MapHash& h, MapHashSeed s) { maphash_set_seed(&h, s); }
inline std::tuple<std::int64_t, Error> maphash_write(MapHash& h, const Slice<std::uint8_t>& b) { return maphash_write(&h, b); }
inline std::tuple<std::int64_t, Error> maphash_write_string(MapHash& h, const std::string& s) { return maphash_write_string(&h, s); }
inline Error maphash_write_byte(MapHash& h, std::uint8_t c) { return maphash_write_byte(&h, c); }
inline std::uint64_t maphash_sum64(MapHash& h) { return maphash_sum64(&h); }
inline Slice<std::uint8_t> maphash_sum(MapHash& h, const Slice<std::uint8_t>& b) { return maphash_sum(&h, b); }
inline std::int64_t maphash_block_size(MapHash& h) { return maphash_block_size(&h); }
inline std::int64_t maphash_size(MapHash& h) { return maphash_size(&h); }

} // namespace gocpp
