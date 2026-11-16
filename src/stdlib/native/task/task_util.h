#pragma once

#include "concurrency/task_runtime.h"
#include "stdlib/native/native.h"
#include "stdlib/native/native_util.h"

#include <cstdint>
#include <string>
#include <vector>

namespace virex {
namespace task_detail {

// every task native needs the runtime the vm handed to the native context.
// running one outside a normal machine is a bug, not a user error, but a clear
// message still beats a null dereference.
inline task_runtime& runtime_of(native_context& ctx, const char* what) {
    if (ctx.runtime == nullptr) {
        throw vm_error(std::string(what) + " needs the task runtime", ctx.pc,
                       "task", what);
    }
    return *ctx.runtime;
}

inline std::int64_t handle_of(native_context& ctx, value v,
                              const char* what) {
    return native::want_int(ctx, v, what);
}

inline value text(native_context& ctx, const std::string& s) {
    return native::text(ctx, s);
}

inline value boolean(bool flag) {
    return make_int(flag ? 1 : 0);
}

inline value label(native_context& ctx, const char* key) {
    return native::text(ctx, key);
}

inline void put(native_context& ctx, object_header* map, const char* key,
                value v) {
    ctx.h.map_set(map, label(ctx, key), v);
}

inline void put_bool(native_context& ctx, object_header* map, const char* key,
                     bool flag) {
    put(ctx, map, key, boolean(flag));
}

inline void put_int(native_context& ctx, object_header* map, const char* key,
                    std::int64_t n) {
    put(ctx, map, key, make_int(n));
}

inline void put_text(native_context& ctx, object_header* map, const char* key,
                     const std::string& s) {
    put(ctx, map, key, text(ctx, s));
}

} // namespace task_detail
} // namespace virex
