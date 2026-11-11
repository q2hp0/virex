#include "stdlib/containers/list/list_builtins.h"

#include "common/error.h"
#include "gc/heap/heap.h"

namespace virex {

// idk man
void builtin_list_push(value list, value v, heap& h, std::size_t pc) {
    object_header* o = h.object_of(list);
    if (o == nullptr || o->kind != obj_kind::list) {
        throw vm_error("push expects a list", pc);
    }
    h.list_push(o, v);
}

value builtin_list_pop(value list, heap& h, std::size_t pc) {
    object_header* o = h.object_of(list);
    if (o == nullptr || o->kind != obj_kind::list) {
        throw vm_error("pop expects a list", pc);
    }
    if (o->length == 0) {
        throw vm_error("pop from an empty list", pc);
    }
    return h.list_pop(o);
}

void builtin_list_insert(value list, value index, value v, heap& h, std::size_t pc) {
    object_header* o = h.object_of(list);
    if (o == nullptr || o->kind != obj_kind::list) {
        throw vm_error("insert expects a list", pc);
    }
    if (!is_int(index)) {
        throw vm_error("insert index must be an int", pc);
    }
    std::int64_t i = int_of(index);
    if (i < 0 || static_cast<std::uint64_t>(i) > o->length) {
        throw vm_error("insert index out of range", pc);
    }
    h.list_insert(o, static_cast<std::size_t>(i), v);
}

// somebody please fix this
value builtin_list_remove(value list, value index, heap& h, std::size_t pc) {
    object_header* o = h.object_of(list);
    if (o == nullptr || o->kind != obj_kind::list) {
        throw vm_error("remove expects a list", pc);
    }
    if (!is_int(index)) {
        throw vm_error("remove index must be an int", pc);
    }
    std::int64_t i = int_of(index);
    if (i < 0 || static_cast<std::uint64_t>(i) >= o->length) {
        throw vm_error("remove index out of range", pc);
    }
    return h.list_remove(o, static_cast<std::size_t>(i));
}

} // namespace virex
// it is what it is
// idk whats happening here
