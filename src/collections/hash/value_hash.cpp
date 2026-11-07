#include "collections/hash/value_hash.h"

#include "gc/heap/heap.h"

#include <cstring>

namespace virex {

namespace {

std::uint32_t mix64(std::uint64_t x) {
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

std::uint32_t hash_value(value v) {
    if (!is_obj(v)) {
        return mix64(v);
    }
    const auto* o = static_cast<const object_header*>(obj_of(v));
    if (o != nullptr && o->kind == obj_kind::string) {
        return hash_bytes(string_data(o), o->length);
    }
    return mix64(static_cast<std::uint64_t>(v));
}

bool key_equal(value a, value b, const heap& h) {
    if (a == b) {
        return true;
    }
    if (!is_obj(a) || !is_obj(b)) {
        return false;
    }
    const object_header* oa = h.object_of(a);
    const object_header* ob = h.object_of(b);
    if (oa == nullptr || ob == nullptr) {
        return false;
    }
    if (oa->kind != obj_kind::string || ob->kind != obj_kind::string) {
        return false;
    }
    if (oa->length != ob->length) {
        return false;
    }
    return std::memcmp(string_data(oa), string_data(ob), oa->length) == 0;
}

} // namespace virex
