#pragma once

#include "common/value.h"

#include <cstddef>
#include <cstdint>

namespace virex {

enum class obj_kind : std::uint8_t {
    string,
    list,
    map,
};

// every heap object starts with this header. strings store their bytes right
// after it; lists own a separate growable buffer so the object identity stays
// stable while the backing store moves.
struct object_header {
    object_header* next;
    value* items;
    std::uint32_t length;
    std::uint32_t capacity;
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

inline std::uint32_t map_pair_count(const object_header* o) {
    return o->length / 2;
}

inline std::size_t object_bytes(const object_header* o) {
    if (o->kind == obj_kind::string) {
        return sizeof(object_header) + static_cast<std::size_t>(o->length) + 1;
    }
    return sizeof(object_header) +
           static_cast<std::size_t>(o->capacity) * sizeof(value);
}

}
