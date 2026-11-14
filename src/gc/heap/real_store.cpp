#include "gc/heap/heap.h"

#include "common/error.h"

#include <cstring>
#include <new>

namespace virex {

object_header* heap::alloc_real(double number) {
    std::size_t total = sizeof(object_header) + sizeof(double);
    void* raw = allocator_.allocate(total);
    if (raw == nullptr) {
        throw allocation_error("heap exhausted");
    }
    auto* o = new (raw) object_header;
    o->next = nullptr;
    o->items = nullptr;
    o->map_slots = nullptr;
    o->length = 0;
    o->capacity = 0;
    o->map_slot_count = 0;
    o->map_used = 0;
    o->type_id = 0;
    o->kind = obj_kind::real;
    o->marked = false;
    o->pad = 0;
    // the double lives after the header instead of inside a tagged word, so
    // every real costs an allocation just to keep the int tag check cheap
    std::memcpy(real_data(o), &number, sizeof(double));
    add_object(o);
    bytes_ += total;
    return o;
}

} // namespace virex
