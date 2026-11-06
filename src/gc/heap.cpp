#include "gc/heap.h"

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

heap::heap(std::size_t capacity) : allocator_(capacity) {
    gray_.reserve(256);
}

object_header* heap::alloc_string(const void* data, std::size_t len) {
    const std::size_t max = std::numeric_limits<std::size_t>::max();
    if (len > max - sizeof(object_header) - 1) {
        throw allocation_error("string is too large");
    }
    std::size_t total = sizeof(object_header) + len + 1;
    void* raw = allocator_.allocate(total);
    if (raw == nullptr) {
        throw allocation_error("heap exhausted");
    }

    auto* o = new (raw) object_header;
    o->next = nullptr;
    o->items = nullptr;
    o->length = checked_size(len, "string is too large");
    o->capacity = 0;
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
    o->length = static_cast<std::uint32_t>(len);
    o->capacity = static_cast<std::uint32_t>(capacity);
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

void heap::list_reserve(object_header* list, std::size_t min_capacity) {
    if (list == nullptr || list->kind != obj_kind::list) {
        throw allocation_error("reserve on a non list");
    }
    if (min_capacity <= list->capacity) {
        return;
    }

    std::size_t cap = list->capacity == 0 ? 4 : list->capacity;
    while (cap < min_capacity) {
        if (cap > std::numeric_limits<std::size_t>::max() / 2) {
            throw allocation_error("list is too large");
        }
        cap *= 2;
    }
    checked_size(cap, "list is too large");

    value* fresh = alloc_items(cap);
    for (std::size_t i = 0; i < cap; ++i) {
        fresh[i] = null_value;
    }
    for (std::uint32_t i = 0; i < list->length; ++i) {
        fresh[i] = list->items[i];
    }

    std::size_t old_bytes = static_cast<std::size_t>(list->capacity) * sizeof(value);
    std::size_t new_bytes = cap * sizeof(value);
    if (list->items != nullptr) {
        allocator_.deallocate(list->items);
    }
    list->items = fresh;
    list->capacity = static_cast<std::uint32_t>(cap);
    bytes_ = bytes_ - old_bytes + new_bytes;
}

void heap::list_push(object_header* list, value v) {
    if (list == nullptr || list->kind != obj_kind::list) {
        throw allocation_error("push on a non list");
    }
    if (list->length == list->capacity) {
        list_reserve(list, static_cast<std::size_t>(list->length) + 1);
    }
    list->items[list->length] = v;
    ++list->length;
}

value heap::list_pop(object_header* list) {
    if (list == nullptr || list->kind != obj_kind::list) {
        throw allocation_error("pop on a non list");
    }
    if (list->length == 0) {
        throw std::out_of_range("pop from an empty list");
    }
    --list->length;
    value v = list->items[list->length];
    list->items[list->length] = null_value;
    return v;
}

void heap::list_insert(object_header* list, std::size_t index, value v) {
    if (list == nullptr || list->kind != obj_kind::list) {
        throw allocation_error("insert on a non list");
    }
    if (index > list->length) {
        throw std::out_of_range("insert index out of range");
    }
    if (list->length == list->capacity) {
        list_reserve(list, static_cast<std::size_t>(list->length) + 1);
    }
    for (std::size_t i = list->length; i > index; --i) {
        list->items[i] = list->items[i - 1];
    }
    list->items[index] = v;
    ++list->length;
}

value heap::list_remove(object_header* list, std::size_t index) {
    if (list == nullptr || list->kind != obj_kind::list) {
        throw allocation_error("remove on a non list");
    }
    if (index >= list->length) {
        throw std::out_of_range("remove index out of range");
    }
    value v = list->items[index];
    for (std::size_t i = index + 1; i < list->length; ++i) {
        list->items[i - 1] = list->items[i];
    }
    --list->length;
    list->items[list->length] = null_value;
    return v;
}

void heap::collect(const value* stack, std::size_t sp,
                   const value* globals, std::size_t global_count) {
    gray_.clear();
    mark_range(stack, sp);
    mark_range(globals, global_count);

    while (!gray_.empty()) {
        object_header* o = gray_.back();
        gray_.pop_back();
        if (o->kind == obj_kind::list) {
            for (std::uint32_t i = 0; i < o->length; ++i) {
                mark_value(o->items[i]);
            }
        }
    }

    sweep();
    ++collections_;
}

void heap::mark_value(value v) {
    if (!is_obj(v)) {
        return;
    }
    auto* o = static_cast<object_header*>(obj_of(v));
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
        if (o->kind == obj_kind::list && o->items != nullptr) {
            allocator_.deallocate(o->items);
        }
        allocator_.deallocate(o);
    }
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
            if (o->capacity != 0 || o->items != nullptr) {
                return false;
            }
            continue;
        }
        if (o->kind != obj_kind::list) {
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
    }
    return true;
}

}
