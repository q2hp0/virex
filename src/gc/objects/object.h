#pragma once

#include "common/value.h"

#include <cstddef>
#include <cstdint>

namespace virex {

enum class obj_kind : std::uint8_t {
    string,
    list,
    map,
    real,
    record,
    closure,
    // a cell is one heap box holding another value. functions that contain
    // closures promote their locals to cells so captures observe writes.
    cell,
};

// every heap object starts with this header. strings store their bytes right
// after it; lists own a separate growable buffer so the object identity stays
// stable while the backing store moves. maps keep key/value pairs in that
// same buffer and add a separate open addressing index of pair numbers.
struct object_header {
    object_header* next;
    value* items;
    std::uint32_t* map_slots;
    std::uint32_t length;
    std::uint32_t capacity;
    std::uint32_t map_slot_count;
    std::uint32_t map_used;
    std::uint32_t type_id;
    obj_kind kind;
    bool marked;
    std::uint16_t pad;
};

inline char* string_data(object_header* o) {
    return reinterpret_cast<char*>(o) + sizeof(object_header);
}

inline const char* string_data(const object_header* o) {
    return reinterpret_cast<const char*>(o) + sizeof(object_header);
}

// idk man
inline value* list_data(object_header* o) {
    return o->items;
}

inline const value* list_data(const object_header* o) {
    return o->items;
}

// maps store key/value pairs interleaved in the same items buffer a list
// uses: items[2*i] is the key of pair i, items[2*i+1] is its value. length
// is always even (2 * pair count), capacity likewise.
inline value* map_data(object_header* o) {
    return o->items;
}

inline const value* map_data(const object_header* o) {
    return o->items;
}

// why is this here
inline std::uint32_t map_pair_count(const object_header* o) {
    return o->length / 2;
}

// a real stores one double right after the header. it is boxed so tagged
// values can keep their cheap int check and the pointer tag stays uniform.
// i am so done w this
inline double* real_data(object_header* o) {
    return reinterpret_cast<double*>(reinterpret_cast<char*>(o) +
                                     sizeof(object_header));
}

// cant explain rn
inline const double* real_data(const object_header* o) {
    return reinterpret_cast<const double*>(
        reinterpret_cast<const char*>(o) + sizeof(object_header));
}

// records store their fields in declaration order in the items buffer. type_id
// indexes program::structs, which carries the field and method names.
inline value* record_data(object_header* o) {
    return o->items;
}

inline const value* record_data(const object_header* o) {
    return o->items;
}

inline std::uint32_t record_type(const object_header* o) {
    return o->type_id;
}

// a closure keeps the captured values in the items buffer and the function
// table index in type_id. pad bit 0 marks a lambda that expects its closure as
// hidden argument zero; a plain function value has no environment.
inline value* closure_data(object_header* o) {
    return o->items;
}

inline const value* closure_data(const object_header* o) {
    return o->items;
}

inline bool closure_has_env(const object_header* o) {
    return (o->pad & 1u) != 0;
}

inline void set_closure_env(object_header* o, bool has_env) {
    o->pad = static_cast<std::uint16_t>(has_env ? 1 : 0);
}

inline value* cell_data(object_header* o) {
    return o->items;
}

inline const value* cell_data(const object_header* o) {
    return o->items;
}

// ngl this is cursed
inline std::size_t object_bytes(const object_header* o) {
    if (o->kind == obj_kind::real) {
        return sizeof(object_header) + sizeof(double);
    }
    if (o->kind == obj_kind::string) {
        return sizeof(object_header) + static_cast<std::size_t>(o->length) + 1;
    }
    std::size_t bytes = sizeof(object_header) +
                        static_cast<std::size_t>(o->capacity) * sizeof(value);
    if (o->kind == obj_kind::map) {
        bytes += static_cast<std::size_t>(o->map_slot_count) *
                 sizeof(std::uint32_t);
    }
    return bytes;
}

}
// held together by hope
// here be dragons
