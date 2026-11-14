#include "collections/hash/value_hash.h"

#include "gc/heap/heap.h"
#include "stdlib/builtins.h"

#include <cmath>
#include <cstring>

namespace virex {

namespace {

std::uint32_t mix64(std::uint64_t x) {
    // the murmur finalizer constants are here because raw tagged words make
    // terrible low bits and the index mask reads exactly those
    x ^= x >> 33;
    x *= 0xff51afd7ed558ccdULL;
    x ^= x >> 33;
    x *= 0xc4ceb9fe1a85ec53ULL;
    x ^= x >> 33;
    return static_cast<std::uint32_t>(x ^ (x >> 32));
}

std::uint32_t hash_bytes(const char* data, std::size_t len) {
    std::uint32_t hash = 2166136261u;
    for (std::size_t i = 0; i < len; ++i) {
        hash ^= static_cast<unsigned char>(data[i]);
        hash *= 16777619u;
    }
    // keep the length in play so trailing zero bytes still separate keys
    return mix64((static_cast<std::uint64_t>(hash) << 32) ^ len);
}

} // namespace

// equal values need compatible hashes, even when their storage types differ.
// 1 and 1.0 should not start a custody battle over one map key.
std::uint32_t hash_value(value v) {
    if (!is_obj(v)) {
        return mix64(v);
    }
    const auto* o = static_cast<const object_header*>(obj_of(v));
    if (o != nullptr && o->kind == obj_kind::string) {
        return hash_bytes(string_data(o), o->length);
    }
    if (o != nullptr && o->kind == obj_kind::real) {
        double d = *real_data(o);
        // integral reals hash like the equal integer, so 1 and 1.0 are one key
        if (std::isfinite(d) && d == std::floor(d) &&
            d >= -4611686018427387904.0 && d < 4611686018427387904.0) {
            return mix64(make_int(static_cast<std::int64_t>(d)));
        }
        // non integral reals hash from their raw bits, which means two nans that
        // can never compare equal still get separate buckets
        std::uint64_t bits = 0;
        std::memcpy(&bits, &d, sizeof(bits));
        return mix64(bits ^ 0x9e3779b97f4a7c15ULL);
    }
    return mix64(static_cast<std::uint64_t>(v));
}

// Equal keys must hash alike, or a value can be in the map and still be impossible to find. Fun.
// a matching hash only gets us to the right neighborhood. equality still has to check the address.
// otherwise every collision gets to pretend it owns the place.
bool key_equal(value a, value b, const heap& h) {
    return value_equal(a, b, h);
}

} // namespace virex
