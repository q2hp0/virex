#include "gc/heap/heap.h"

#include "collections/map/map_index.h"
#include "common/error.h"

#include <algorithm>
#include <cstring>
#include <limits>
#include <new>
#include <stdexcept>

namespace virex {

namespace {

std::uint32_t checked_size(std::size_t n, const char* what) {
    if (n > std::numeric_limits<std::uint32_t>::max()) {
        throw allocation_error(what);
    }
    return static_cast<std::uint32_t>(n);
}

}

heap::heap(std::size_t capacity, std::size_t max_capacity)
    : allocator_(capacity, max_capacity) {
    gray_.reserve(256);
}

object_header* heap::alloc_string(const void* data, std::size_t len) {
    const std::size_t max = std::numeric_limits<std::size_t>::max();
    if (len > max - sizeof(object_header) - 1) {
        throw allocation_error("string is too large");
    }
    // the terminator is budgeted into the allocation even though length already
    // knows where the string stops, so every string pays one byte for comfort
    std::size_t total = sizeof(object_header) + len + 1;
    void* raw = allocator_.allocate(total);
    if (raw == nullptr) {
        throw allocation_error("heap exhausted");
    }

    auto* o = new (raw) object_header;
    o->next = nullptr;
    o->items = nullptr;
    o->map_slots = nullptr;
    o->length = checked_size(len, "string is too large");
    o->capacity = 0;
    o->map_slot_count = 0;
    o->map_used = 0;
    o->type_id = 0;
    o->kind = obj_kind::string;
    o->marked = false;
    o->pad = 0;
    char* dst = string_data(o);
    if (len != 0 && data != nullptr) {
        std::memcpy(dst, data, len);
    }
    dst[len] = '\0';
    add_object(o);
    bytes_ += total;
    return o;
}

object_header* heap::alloc_list(std::size_t len) {
    std::size_t cap = std::max<std::size_t>(len, 4);
    return alloc_list(len, cap);
}

object_header* heap::alloc_list(std::size_t len, std::size_t capacity) {
    if (capacity < len) {
        capacity = len;
    }
    checked_size(len, "list is too large");
    checked_size(capacity, "list is too large");

    // the header and the item buffer are two separate allocator calls, so the
    // catch below exists purely to hand the header back when items fail
    void* raw = allocator_.allocate(sizeof(object_header));
    if (raw == nullptr) {
        throw allocation_error("heap exhausted");
    }

    value* items = nullptr;
    try {
        if (capacity != 0) {
            items = alloc_items(capacity);
        }
    } catch (const allocation_error&) {
        allocator_.deallocate(raw);
        throw;
    }

    auto* o = new (raw) object_header;
    o->next = nullptr;
    o->items = items;
    o->map_slots = nullptr;
    o->length = static_cast<std::uint32_t>(len);
    o->capacity = static_cast<std::uint32_t>(capacity);
    o->map_slot_count = 0;
    o->map_used = 0;
    o->type_id = 0;
    o->kind = obj_kind::list;
    o->marked = false;
    o->pad = 0;
    for (std::size_t i = 0; i < capacity; ++i) {
        items[i] = null_value;
    }
    add_object(o);
    bytes_ += sizeof(object_header) + capacity * sizeof(value);
    return o;
}

object_header* heap::alloc_map() {    void* raw = allocator_.allocate(sizeof(object_header));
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
    o->kind = obj_kind::map;
    o->marked = false;
    o->pad = 0;
    add_object(o);
    bytes_ += sizeof(object_header);
    return o;
}

object_header* heap::alloc_record(std::uint32_t type_id, std::size_t field_count) {
    checked_size(field_count, "record is too large");

    // fields are allocated before the header, which is why the failure path has
    // to remember the field buffer it already owns
    value* items = nullptr;
    if (field_count != 0) {
        items = alloc_items(field_count);
        for (std::size_t i = 0; i < field_count; ++i) {
            items[i] = null_value;
        }
    }

    void* raw = allocator_.allocate(sizeof(object_header));
    if (raw == nullptr) {
        if (items != nullptr) {
            allocator_.deallocate(items);
        }
        throw allocation_error("heap exhausted");
    }
    auto* o = new (raw) object_header;
    o->next = nullptr;
    o->items = items;
    o->map_slots = nullptr;
    o->length = static_cast<std::uint32_t>(field_count);
    o->capacity = static_cast<std::uint32_t>(field_count);
    o->map_slot_count = 0;
    o->map_used = 0;
    o->type_id = type_id;
    o->kind = obj_kind::record;
    o->marked = false;
    o->pad = 0;
    add_object(o);
    bytes_ += sizeof(object_header) + field_count * sizeof(value);
    return o;
}

object_header* heap::alloc_closure(std::uint32_t function_id,
                                   const value* captures, std::size_t count,
                                   bool has_env) {
    checked_size(count, "closure is too large");

    value* items = nullptr;
    if (count != 0) {
        items = alloc_items(count);
        for (std::size_t i = 0; i < count; ++i) {
            items[i] = captures[i];
        }
    }

    void* raw = allocator_.allocate(sizeof(object_header));
    if (raw == nullptr) {
        if (items != nullptr) {
            allocator_.deallocate(items);
        }
        throw allocation_error("heap exhausted");
    }
    auto* o = new (raw) object_header;
    o->next = nullptr;
    o->items = items;
    o->map_slots = nullptr;
    o->length = static_cast<std::uint32_t>(count);
    o->capacity = static_cast<std::uint32_t>(count);
    o->map_slot_count = 0;
    o->map_used = 0;
    o->type_id = function_id;
    o->kind = obj_kind::closure;
    o->marked = false;
    // the pad bit records whether the calling convention expects the closure as
    // a hidden argument, which is a lot of meaning for one bit
    set_closure_env(o, has_env);
    add_object(o);
    bytes_ += sizeof(object_header) + count * sizeof(value);
    return o;
}

object_header* heap::alloc_cell(value v) {
    value* items = alloc_items(1);
    items[0] = v;

    void* raw = allocator_.allocate(sizeof(object_header));
    if (raw == nullptr) {
        allocator_.deallocate(items);
        throw allocation_error("heap exhausted");
    }
    auto* o = new (raw) object_header;
    o->next = nullptr;
    o->items = items;
    o->map_slots = nullptr;
    o->length = 1;
    o->capacity = 1;
    o->map_slot_count = 0;
    o->map_used = 0;
    o->type_id = 0;
    o->kind = obj_kind::cell;
    o->marked = false;
    o->pad = 0;
    add_object(o);
    bytes_ += sizeof(object_header) + sizeof(value);
    return o;
}

value* heap::alloc_items(std::size_t count) {
    if (count == 0) {
        return nullptr;
    }
    if (count > std::numeric_limits<std::size_t>::max() / sizeof(value)) {
        throw allocation_error("list is too large");
    }
    void* raw = allocator_.allocate(count * sizeof(value));
    if (raw == nullptr) {
        throw allocation_error("heap exhausted");
    }
    return static_cast<value*>(raw);
}

void heap::reserve_items(object_header* o, std::size_t min_capacity) {
    if (min_capacity <= o->capacity) {
        return;
    }

    // growth starts at four and doubles, so a list that ends up holding five
    // items paid for eight and copied the first four to get there
    std::size_t cap = o->capacity == 0 ? 4 : o->capacity;
    while (cap < min_capacity) {
        if (cap > std::numeric_limits<std::size_t>::max() / 2) {
            throw allocation_error("object is too large");
        }
        cap *= 2;
    }
    checked_size(cap, "object is too large");

    value* fresh = alloc_items(cap);
    for (std::size_t i = 0; i < cap; ++i) {
        fresh[i] = null_value;
    }
    for (std::uint32_t i = 0; i < o->length; ++i) {
        fresh[i] = o->items[i];
    }

    std::size_t old_bytes = static_cast<std::size_t>(o->capacity) * sizeof(value);
    std::size_t new_bytes = cap * sizeof(value);
    if (o->items != nullptr) {
        allocator_.deallocate(o->items);
    }
    o->items = fresh;
    o->capacity = static_cast<std::uint32_t>(cap);
    bytes_ = bytes_ - old_bytes + new_bytes;
}

void heap::collect(const value* stack, std::size_t sp,
                   const value* globals, std::size_t global_count) {
    // start from the vm stack and globals. miss a live root here and gc will happily ruin someone's day.
    // so, maybe do not miss one.
    gray_.clear();
    mark_range(stack, sp);
    mark_range(globals, global_count);
    // suspended tasks and channel buffers mark themselves through registered
    // callbacks. they have to run before the gray stack is drained, because a
    // callback only pushes new objects onto it.
    for (std::size_t i = 0; i < root_markers_.size(); ++i) {
        root_markers_[i].second(*this);
    }

    // the gray stack is drained iteratively because marking a deeply nested list
    // recursively would overflow the real stack before the heap runs out
    while (!gray_.empty()) {
        object_header* o = gray_.back();
        gray_.pop_back();
        if (o->kind == obj_kind::list || o->kind == obj_kind::map ||
            o->kind == obj_kind::record || o->kind == obj_kind::closure ||
            o->kind == obj_kind::cell) {
            for (std::uint32_t i = 0; i < o->length; ++i) {
                mark_value(o->items[i]);
            }
        }
    }

    // Reachability is settled; sweep gets to handle the eviction notices.
    // marking is finished, which means we can finally reclaim what nobody reached.
    // sweeping early would be a great way to delete objects that are still in use. not today.
    sweep();
    ++collections_;
}

void heap::mark_value(value v) {
    if (!is_obj(v)) {
        return;
    }
    auto* o = static_cast<object_header*>(obj_of(v));
    // ownership is checked before the mark bit is read, so a garbage pointer from
    // a corrupted root fails here instead of during the sweep
    if (!allocator_.owns(o) || o->marked) {
        return;
    }
    o->marked = true;
    gray_.push_back(o);
}

void heap::mark_range(const value* roots, std::size_t n) {
    if (roots == nullptr) {
        return;
    }
    for (std::size_t i = 0; i < n; ++i) {
        mark_value(roots[i]);
    }
}

void heap::add_root_marker(const void* owner, root_marker marker) {
    root_markers_.emplace_back(owner, std::move(marker));
}

void heap::remove_root_marker(const void* owner) {
    for (auto it = root_markers_.begin(); it != root_markers_.end(); ++it) {
        if (it->first == owner) {
            root_markers_.erase(it);
            return;
        }
    }
}

object_header* heap::object_of(value v) const {
    if (!is_obj(v)) {
        return nullptr;
    }
    auto* o = static_cast<object_header*>(obj_of(v));
    if (!allocator_.owns(o)) {
        return nullptr;
    }
    return o;
}

bool heap::owns_object(value v) const {
    return object_of(v) != nullptr;
}

void heap::sweep() {
    // the link pointer aims at the previous object's next field, letting the
    // sweep unlink a dead object without tracking its predecessor separately
    object_header** link = &objects_;
    std::size_t freed = 0;
    while (*link != nullptr) {
        object_header* o = *link;
        if (o->marked) {
            o->marked = false;
            link = &o->next;
            continue;
        }
        std::size_t total = object_bytes(o);
        *link = o->next;
        bytes_ -= total;
        --live_count_;
        ++freed;
        if ((o->kind == obj_kind::list || o->kind == obj_kind::map ||
             o->kind == obj_kind::record ||
             o->kind == obj_kind::closure ||
             o->kind == obj_kind::cell) && o->items != nullptr) {
            allocator_.deallocate(o->items);
        }
        if (o->kind == obj_kind::map && o->map_slots != nullptr) {
            allocator_.deallocate(o->map_slots);
        }
        allocator_.deallocate(o);
    }
    // count the casualties; even garbage collection apparently needs a receipt
    last_freed_ = freed;
}

void heap::add_object(object_header* o) {
    o->next = objects_;
    objects_ = o;
    ++live_count_;
}

bool heap::validate() const {
    if (!allocator_.validate()) {
        return false;
    }
    for (const object_header* o = objects_; o != nullptr; o = o->next) {
        if (!allocator_.owns(o)) {
            return false;
        }
        if (o->kind == obj_kind::string) {
            if (o->capacity != 0 || o->items != nullptr ||
                o->map_slots != nullptr || o->map_slot_count != 0 ||
                o->map_used != 0) {
                return false;
            }
            continue;
        }
        if (o->kind == obj_kind::real) {
            if (o->capacity != 0 || o->items != nullptr ||
                o->map_slots != nullptr || o->map_slot_count != 0 ||
                o->map_used != 0) {
                return false;
            }
            continue;
        }
        if (o->kind == obj_kind::record || o->kind == obj_kind::closure ||
            o->kind == obj_kind::cell) {
            if (o->map_slots != nullptr || o->map_slot_count != 0 ||
                o->map_used != 0) {
                return false;
            }
            if (o->capacity < o->length) {
                return false;
            }
            if (o->capacity == 0) {
                if (o->items != nullptr) {
                    return false;
                }
            } else {
                if (o->items == nullptr || !allocator_.owns(o->items)) {
                    return false;
                }
                if ((reinterpret_cast<std::uintptr_t>(o->items) & 7u) != 0) {
                    return false;
                }
            }
            continue;
        }
        if (o->kind != obj_kind::list && o->kind != obj_kind::map) {
            return false;
        }
        if (o->kind == obj_kind::map && (o->length % 2) != 0) {
            return false;
        }
        if (o->capacity < o->length) {
            return false;
        }
        if (o->capacity == 0) {
            if (o->items != nullptr) {
                return false;
            }
        } else {
            if (o->items == nullptr || !allocator_.owns(o->items)) {
                return false;
            }
            if ((reinterpret_cast<std::uintptr_t>(o->items) & 7u) != 0) {
                return false;
            }
        }
        if (o->kind != obj_kind::map) {
            if (o->map_slots != nullptr || o->map_slot_count != 0 ||
                o->map_used != 0) {
                return false;
            }
            continue;
        }

        const std::uint32_t pairs = o->length / 2;
        if (o->map_slot_count == 0) {
            if (pairs != 0 || o->map_slots != nullptr || o->map_used != 0) {
                return false;
            }
            continue;
        }
        if (o->map_slots == nullptr || !allocator_.owns(o->map_slots)) {
            return false;
        }
        if ((reinterpret_cast<std::uintptr_t>(o->map_slots) & 3u) != 0) {
            return false;
        }
        if ((o->map_slot_count & (o->map_slot_count - 1)) != 0 ||
            o->map_slot_count < 8) {
            return false;
        }
        if (o->map_used > o->map_slot_count) {
            return false;
        }
        std::uint32_t occupied = 0;
        std::uint32_t tombstones = 0;
        for (std::uint32_t i = 0; i < o->map_slot_count; ++i) {
            const std::uint32_t mark = o->map_slots[i];
            if (mark == map_index::empty) {
                continue;
            }
            if (mark == map_index::tombstone) {
                ++tombstones;
                continue;
            }
            if (mark - 1 >= pairs) {
                return false;
            }
            ++occupied;
        }
        if (occupied != pairs || occupied + tombstones != o->map_used) {
            return false;
        }
        // every pair is looked up again through the index, so a slot that still
        // points at the wrong pair is caught before the next collection
        if (pairs != 0) {
            for (std::uint32_t p = 0; p < pairs; ++p) {
                map_index::probe_result found = map_index::probe(
                    o->map_slots, o->map_slot_count, o->items, pairs,
                    o->items[2 * p], *this);
                if (!found.found || found.pair != p) {
                    return false;
                }
            }
        }
    }
    return true;
}

}
