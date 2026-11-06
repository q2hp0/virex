#pragma once

#include "gc/object.h"
#include "memory/block_allocator.h"

#include <cstddef>
#include <vector>

namespace virex {

class heap {
public:
    explicit heap(std::size_t capacity);

    heap(const heap&) = delete;
    heap& operator=(const heap&) = delete;

    object_header* alloc_string(const void* data, std::size_t len);
    object_header* alloc_list(std::size_t len);
    object_header* alloc_list(std::size_t len, std::size_t capacity);

    void collect(const value* stack, std::size_t sp,
                 const value* globals, std::size_t global_count);

    void mark_value(value v);
    void mark_range(const value* roots, std::size_t n);

    void list_reserve(object_header* list, std::size_t min_capacity);
    void list_push(object_header* list, value v);
    value list_pop(object_header* list);
    void list_insert(object_header* list, std::size_t index, value v);
    value list_remove(object_header* list, std::size_t index);

    size_t live_objects() const { return live_count_; }
    size_t live_bytes() const { return bytes_; }
    size_t capacity() const { return allocator_.capacity(); }
    size_t collections() const { return collections_; }
    size_t last_freed() const { return last_freed_; }
    size_t free_bytes() const { return allocator_.free_bytes(); }
    std::size_t largest_free() const { return allocator_.largest_free(); }

    object_header* first_object() { return objects_; }
    const object_header* first_object() const { return objects_; }
    object_header* object_of(value v) const;
    bool owns_object(value v) const;

    bool validate() const;

private:
    void sweep();
    void add_object(object_header* o);
    value* alloc_items(std::size_t count);

    block_allocator allocator_;
    object_header* objects_ = nullptr;
    std::size_t bytes_ = 0;
    std::size_t live_count_ = 0;
    std::size_t collections_ = 0;
    std::size_t last_freed_ = 0;
    std::vector<object_header*> gray_;
};

}
