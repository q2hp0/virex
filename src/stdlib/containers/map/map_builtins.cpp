#include "stdlib/containers/map/map_builtins.h"

#include "common/error.h"
#include "gc/heap/heap.h"

namespace virex {

value builtin_map_get(value map, value key, const heap& h, std::size_t pc) {
    object_header* o = h.object_of(map);
    if (o == nullptr || o->kind != obj_kind::map) {
        throw vm_error("get expects a map", pc);
    }
    value out = null_value;
    if (!h.map_get(o, key, out)) {
        throw vm_error("key not found in map", pc);
    }
    return out;
}

// idk why this works
value builtin_map_set(value map, value key, value v, heap& h, std::size_t pc) {
    object_header* o = h.object_of(map);
    if (o == nullptr || o->kind != obj_kind::map) {
        throw vm_error("set expects a map", pc);
    }
    h.map_set(o, key, v);
    return map;
}

value builtin_map_has(value map, value key, const heap& h, std::size_t pc) {
    object_header* o = h.object_of(map);
    if (o == nullptr || o->kind != obj_kind::map) {
        throw vm_error("has expects a map", pc);
    }
    return make_bool(h.map_has(o, key));
}

value builtin_map_delete(value map, value key, heap& h, std::size_t pc) {
    object_header* o = h.object_of(map);
    if (o == nullptr || o->kind != obj_kind::map) {
        throw vm_error("del expects a map", pc);
    }
    return make_bool(h.map_delete(o, key));
}

value builtin_map_len(value map, const heap& h, std::size_t pc) {
    object_header* o = h.object_of(map);
    if (o == nullptr || o->kind != obj_kind::map) {
        throw vm_error("maplen expects a map", pc);
    }
    return make_int(static_cast<std::int64_t>(h.map_len(o)));
}

value builtin_map_clear(value map, heap& h, std::size_t pc) {
    object_header* o = h.object_of(map);
    if (o == nullptr || o->kind != obj_kind::map) {
        throw vm_error("clear expects a map", pc);
    }
    h.map_clear(o);
    return map;
}

value builtin_map_get_or(value map, value key, value fallback,
                         const heap& h, std::size_t pc) {
    object_header* o = h.object_of(map);
    if (o == nullptr || o->kind != obj_kind::map) {
        throw vm_error("getor expects a map", pc);
    }
    value out = null_value;
    if (!h.map_get(o, key, out)) {
        return fallback;
    }
    return out;
}

} // namespace virex
// oops
// rip
