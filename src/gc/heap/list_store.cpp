#include "gc/heap/heap.h"

#include "common/error.h"

#include <algorithm>
#include <limits>

namespace virex {

void heap::list_reserve(object_header* list, std::size_t min_capacity) {
    if (list == nullptr || list->kind != obj_kind::list) {
        throw allocation_error("reserve on a non list");
    }
    reserve_items(list, min_capacity);
}

void heap::list_push(object_header* list, value v) {
    if (list == nullptr || list->kind != obj_kind::list) {
        throw allocation_error("push on a non list");
    }
    // the reserve asks for exactly one more slot and trusts the doubling inside
    // to turn that into room for the next few pushes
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
    // the tail shifts down one element at a time and the vacated last slot is
    // nulled so the collector does not keep the removed value alive
    value v = list->items[index];
    for (std::size_t i = index + 1; i < list->length; ++i) {
        list->items[i - 1] = list->items[i];
    }
    --list->length;
    list->items[list->length] = null_value;
    return v;
}

} // namespace virex
