#pragma once

#include "gc/objects/object.h"
#include "memory/block_allocator.h"

#include <cstddef>
#include <functional>
#include <utility>
#include <vector>

namespace virex {

struct program;

class heap {
public:
    explicit heap(std::size_t capacity, std::size_t max_capacity = 0);

    heap(const heap&) = delete;
    heap& operator=(const heap&) = delete;

    object_header* alloc_string(const void* data, std::size_t len);
    object_header* alloc_list(std::size_t len);
    object_header* alloc_list(std::size_t len, std::size_t capacity);
    object_header* alloc_map();
    object_header* alloc_real(double value);
    object_header* alloc_record(std::uint32_t type_id, std::size_t field_count);
    object_header* alloc_closure(std::uint32_t function_id,
                                 const value* captures, std::size_t count,
                                 bool has_env);
    object_header* alloc_cell(value v);

    // record formatting and diagnostics need the type and member names that
    // live with the bytecode. the vm binds itself here after construction.
    void bind_program(const program* p) { program_ = p; }
    const program* type_program() const { return program_; }

    void collect(const value* stack, std::size_t sp,
                 const value* globals, std::size_t global_count);

    void mark_value(value v);
    void mark_range(const value* roots, std::size_t n);

    // roots that do not live in one contiguous vm stack. a suspended task, a
    // channel buffer, and anything else holding values between instructions
    // has to keep them alive across a collection triggered by another task.
    // markers run on every collection and may only call mark_value/mark_range.
    using root_marker = std::function<void(heap&)>;
    void add_root_marker(const void* owner, root_marker marker);
    void remove_root_marker(const void* owner);

    void list_reserve(object_header* list, std::size_t min_capacity);
    void list_push(object_header* list, value v);
    value list_pop(object_header* list);
    void list_insert(object_header* list, std::size_t index, value v);
    value list_remove(object_header* list, std::size_t index);

    // maps keep insertion ordered pairs in the items buffer and use a separate
    // open addressing index of pair numbers, so lookup, update and delete are
    // O(1) on average while keys/values iteration stays deterministic.
    bool map_find(const object_header* map, value key, std::size_t& pair_out) const;
    bool map_has(const object_header* map, value key) const;
    bool map_get(const object_header* map, value key, value& out) const;
    void map_set(object_header* map, value key, value v);
    bool map_delete(object_header* map, value key);
    void map_clear(object_header* map);
    std::size_t map_len(const object_header* map) const;

    size_t live_objects() const { return live_count_; }
    size_t live_bytes() const { return bytes_; }
    size_t capacity() const { return allocator_.capacity(); }
    size_t max_capacity() const { return allocator_.max_capacity(); }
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
    std::uint32_t* alloc_map_slots(std::uint32_t count);
    void reserve_items(object_header* o, std::size_t min_capacity);
    void map_reindex(object_header* map, std::uint32_t slot_count);
    void map_ensure_index(object_header* map, std::uint32_t extra_pairs);

    block_allocator allocator_;
    object_header* objects_ = nullptr;
    const program* program_ = nullptr;
    std::size_t bytes_ = 0;
    std::size_t live_count_ = 0;
    std::size_t collections_ = 0;
    std::size_t last_freed_ = 0;
    std::vector<std::pair<const void*, root_marker>> root_markers_;
    std::vector<object_header*> gray_;
};

}
