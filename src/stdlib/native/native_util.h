#pragma once

#include "common/error.h"
#include "common/value.h"
#include "gc/heap/heap.h"

#include <cstdint>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace virex {
namespace native {

inline std::string want_text(native_context& ctx, value v, const char* what) {
    object_header* o = ctx.h.object_of(v);
    if (o == nullptr || o->kind != obj_kind::string) {
        throw vm_error(std::string(what) + " expects a string", ctx.pc, "type");
    }
    return std::string(string_data(o), o->length);
}

inline std::int64_t want_int(native_context& ctx, value v, const char* what) {
    if (!is_int(v)) {
        throw vm_error(std::string(what) + " expects an int", ctx.pc, "type");
    }
    return int_of(v);
}

inline double want_real(native_context& ctx, value v, const char* what) {
    if (is_int(v)) {
        return static_cast<double>(int_of(v));
    }
    object_header* o = ctx.h.object_of(v);
    if (o == nullptr || o->kind != obj_kind::real) {
        throw vm_error(std::string(what) + " expects a number", ctx.pc, "type");
    }
    return *real_data(o);
}

inline object_header* want_list(native_context& ctx, value v, const char* what) {
    object_header* o = ctx.h.object_of(v);
    if (o == nullptr || o->kind != obj_kind::list) {
        throw vm_error(std::string(what) + " expects a list", ctx.pc, "type");
    }
    return o;
}

inline object_header* want_map(native_context& ctx, value v, const char* what) {
    object_header* o = ctx.h.object_of(v);
    if (o == nullptr || o->kind != obj_kind::map) {
        throw vm_error(std::string(what) + " expects a map", ctx.pc, "type");
    }
    return o;
}

inline value text(native_context& ctx, const std::string& s) {
    return make_obj(ctx.h.alloc_string(s.data(), s.size()));
}

inline value real(native_context& ctx, double v) {
    return make_obj(ctx.h.alloc_real(v));
}

inline value list(native_context& ctx, const std::vector<value>& items) {
    object_header* out = ctx.h.alloc_list(items.size());
    for (std::size_t i = 0; i < items.size(); ++i) {
        list_data(out)[i] = items[i];
    }
    return make_obj(out);
}

inline value list_of_text(native_context& ctx,
                          const std::vector<std::string>& items) {
    object_header* out = ctx.h.alloc_list(items.size());
    for (std::size_t i = 0; i < items.size(); ++i) {
        list_data(out)[i] = text(ctx, items[i]);
    }
    return make_obj(out);
}

inline void set_text(native_context& ctx, object_header* map, const char* key,
                     value v) {
    ctx.h.map_set(map, text(ctx, key), v);
}

inline value map_get(native_context& ctx, object_header* map, const char* key) {
    value out = null_value;
    if (!ctx.h.map_get(map, text(ctx, key), out)) {
        throw vm_error(std::string("missing key: ") + key, ctx.pc, "key");
    }
    return out;
}

[[noreturn]] inline void fail_errno(native_context& ctx, const char* what,
                                    int error) {
    throw vm_error(std::string(what) + ": " + std::strerror(error), ctx.pc,
                   "os", "runtime", error);
}

} // namespace native
} // namespace virex
