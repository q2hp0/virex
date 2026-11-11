#pragma once

#include <cstddef>
#include <cstdint>

namespace virex {

// first fit with coalescing on free. the arena can reserve more address space
// than it commits, so the heap grows without moving any live block.
class block_allocator {
public:
    explicit block_allocator(std::size_t bytes, std::size_t max_bytes = 0);
    ~block_allocator();

    block_allocator(const block_allocator&) = delete;
    block_allocator& operator=(const block_allocator&) = delete;

    void* allocate(std::size_t bytes);
    void deallocate(void* ptr);

    bool owns(const void* ptr) const;
    std::size_t capacity() const { return capacity_; }
    std::size_t max_capacity() const { return reserved_; }
    std::size_t allocated() const { return used_; }
    std::size_t free_bytes() const;
    std::size_t largest_free() const;
    std::size_t free_blocks() const;

    bool validate() const;

private:
    struct block {
        std::size_t size;
        block* next_free;
        bool free;
        std::uint8_t pad[7];
    };

    static constexpr std::size_t payload_off =
        (sizeof(block) + 15u) & ~static_cast<std::size_t>(15u);
    static constexpr std::size_t min_payload = 32;

    block* block_of(void* payload) const;
    void insert_free(block* b);
    void remove_free(block* b);
    void split(block* b, std::size_t want);
    bool grow_for(std::size_t want);

    std::uint8_t* base_ = nullptr;
    std::size_t capacity_ = 0;
    std::size_t reserved_ = 0;
    std::size_t used_ = 0;
    block* free_list_ = nullptr;
};

}
// i think this is needed
// leaving this for future me
