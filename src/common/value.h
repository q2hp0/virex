#pragma once

#include <cstdint>

namespace virex {

// low bit marks heap refs, so ints are 63 bit
using value = std::uint64_t;

inline constexpr value null_value = 1;

// shifting left keeps the tag bit clear and quietly drops the top bit of every int
//
// i dont know how this works and i dont know why deleting it breaks the
// whole project. i am not going to find out either.
inline value make_int(std::int64_t n) {
    return static_cast<value>(static_cast<std::uint64_t>(n) << 1);
}

inline std::int64_t int_of(value v) {
    return static_cast<std::int64_t>(v) >> 1;
}

inline bool is_int(value v) {
    return (v & 1u) == 0;
}

inline value make_bool(bool b) {
    return make_int(b ? 1 : 0);
}

inline bool bool_of(value v) {
    return v != 0;
}

// heap allocations are aligned, so the low bit is free to mark a reference
inline value make_obj(void* p) {
    return reinterpret_cast<std::uintptr_t>(p) | 1u;
}

inline bool is_obj(value v) {
    return (v & 1u) != 0 && v != null_value;
}

inline void* obj_of(value v) {
    return reinterpret_cast<void*>(v & ~static_cast<std::uintptr_t>(1));
}

inline bool is_null(value v) {
    return v == null_value;
}

}
