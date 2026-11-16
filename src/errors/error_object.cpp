#include "errors/error_object.h"

#include "gc/heap/heap.h"

#include <cstring>
#include <utility>

namespace virex {
namespace errors {

namespace {

bool same_string(const object_header* o, const char* key) {
    if (o == nullptr || o->kind != obj_kind::string) {
        return false;
    }
    const std::size_t len = std::strlen(key);
    return o->length == len &&
           std::memcmp(string_data(o), key, len) == 0;
}

const object_header* as_map(const heap& h, value v) {
    object_header* o = h.object_of(v);
    if (o == nullptr || o->kind != obj_kind::map) {
        return nullptr;
    }
    return o;
}

bool find_pair(const heap& h, const object_header* map, const char* key,
               value& out) {
    const std::uint32_t pairs = map_pair_count(map);
    const value* items = map_data(map);
    for (std::uint32_t i = 0; i < pairs; ++i) {
        const object_header* k = h.object_of(items[2 * i]);
        if (same_string(k, key)) {
            out = items[2 * i + 1];
            return true;
        }
    }
    return false;
}

value make_text(heap& h, const std::string& s) {
    return make_obj(h.alloc_string(s.data(), s.size()));
}

void put(heap& h, object_header* map, const char* key, value v) {
    h.map_set(map, make_text(h, key), v);
}

void put_text(heap& h, object_header* map, const char* key,
              const std::string& s) {
    put(h, map, key, make_text(h, s));
}

} // namespace

value make_error(heap& h, const std::string& message, const std::string& kind,
                 const std::string& name, int code, std::size_t pc,
                 const std::string& trace) {
    object_header* map = h.alloc_map();
    // the marker goes in first so even a partially built map is recognisable
    put(h, map, marker_key, make_int(1));
    put_text(h, map, message_key, message);
    put_text(h, map, kind_key, kind);
    put_text(h, map, name_key, name);
    put(h, map, code_key, make_int(code));
    put(h, map, pc_key, make_int(static_cast<std::int64_t>(pc)));
    if (!trace.empty()) {
        put_text(h, map, trace_key, trace);
    }
    return make_obj(map);
}

bool is_error(const heap& h, value v) {
    const object_header* map = as_map(h, v);
    if (map == nullptr) {
        return false;
    }
    value marker = null_value;
    if (!find_pair(h, map, marker_key, marker)) {
        return false;
    }
    return is_int(marker) && int_of(marker) == 1;
}

bool read_field(const heap& h, value v, const char* key, value& out) {
    const object_header* map = as_map(h, v);
    if (map == nullptr || !find_pair(h, map, key, out)) {
        return false;
    }
    return true;
}

std::string text_field(const heap& h, value v, const char* key) {
    value field = null_value;
    if (!read_field(h, v, key, field)) {
        return std::string();
    }
    object_header* o = h.object_of(field);
    if (o == nullptr || o->kind != obj_kind::string) {
        return std::string();
    }
    return std::string(string_data(o), o->length);
}

std::int64_t int_field(const heap& h, value v, const char* key) {
    value field = null_value;
    if (!read_field(h, v, key, field) || !is_int(field)) {
        return 0;
    }
    return int_of(field);
}

} // namespace errors
} // namespace virex
