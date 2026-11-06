#include "memory/block_allocator.h"

#include "common/error.h"
#include "memory/sys_mem.h"

#include <algorithm>
#include <string>

namespace virex {

namespace {

std::size_t align16(std::size_t n) {
    return (n + 15u) & ~static_cast<std::size_t>(15u);
}

std::size_t round_page(std::size_t n) {
    std::size_t p = vx_page_size();
    return ((n + p - 1) / p) * p;
}

}

block_allocator::block_allocator(std::size_t bytes) {
    if (bytes < payload_off + min_payload) {
        bytes = payload_off + min_payload;
    }
    mapped_ = round_page(bytes);
    base_ = static_cast<std::uint8_t*>(vx_mem_map(mapped_));
    if (base_ == nullptr) {
        throw allocation_error("cannot map heap");
    }
    capacity_ = mapped_;

    block* first = reinterpret_cast<block*>(base_);
    first->size = capacity_;
    first->next_free = nullptr;
    first->free = true;
    free_list_ = first;
}

block_allocator::~block_allocator() {
    if (base_ != nullptr) {
        vx_mem_unmap(base_, mapped_);
        base_ = nullptr;
        capacity_ = 0;
        free_list_ = nullptr;
    }
}

void* block_allocator::allocate(std::size_t bytes) {
    std::size_t want = align16(std::max<std::size_t>(bytes, 1));
    if (want > capacity_) {
        return nullptr;
    }

    block* prev = nullptr;
    block* b = free_list_;
    while (b != nullptr) {
        if (b->size >= payload_off + want) {
            break;
        }
        prev = b;
        b = b->next_free;
    }
    if (b == nullptr) {
        return nullptr;
    }

    if (prev == nullptr) {
        free_list_ = b->next_free;
    } else {
        prev->next_free = b->next_free;
    }
    b->next_free = nullptr;
    b->free = false;

    std::size_t total = payload_off + want;
    if (b->size >= total + payload_off + min_payload) {
        block* rest = reinterpret_cast<block*>(reinterpret_cast<std::uint8_t*>(b) + total);
        rest->size = b->size - total;
        rest->free = true;
        rest->next_free = nullptr;
        b->size = total;
        insert_free(rest);
    }

    used_ += b->size - payload_off;
    return reinterpret_cast<std::uint8_t*>(b) + payload_off;
}

void block_allocator::deallocate(void* ptr) {
    if (ptr == nullptr) {
        return;
    }
    if (!owns(ptr)) {
        throw allocation_error("free outside heap");
    }
    block* b = block_of(ptr);
    if (b->free) {
        throw allocation_error("double free");
    }
    if (reinterpret_cast<std::uint8_t*>(b) + payload_off != ptr) {
        throw allocation_error("free of a bad pointer");
    }
    used_ -= b->size - payload_off;
    b->free = true;
    b->next_free = nullptr;
    insert_free(b);
}

bool block_allocator::owns(const void* ptr) const {
    const auto* p = static_cast<const std::uint8_t*>(ptr);
    return p >= base_ && p < base_ + capacity_;
}

std::size_t block_allocator::free_bytes() const {
    std::size_t total = 0;
    for (block* b = free_list_; b != nullptr; b = b->next_free) {
        total += b->size - payload_off;
    }
    return total;
}

std::size_t block_allocator::largest_free() const {
    std::size_t best = 0;
    for (block* b = free_list_; b != nullptr; b = b->next_free) {
        best = std::max(best, b->size - payload_off);
    }
    return best;
}

std::size_t block_allocator::free_blocks() const {
    std::size_t n = 0;
    for (block* b = free_list_; b != nullptr; b = b->next_free) {
        ++n;
    }
    return n;
}

bool block_allocator::validate() const {
    const block* prev = nullptr;
    for (const block* b = free_list_; b != nullptr; b = b->next_free) {
        const auto* raw = reinterpret_cast<const std::uint8_t*>(b);
        if (raw < base_ || raw + b->size > base_ + capacity_) {
            return false;
        }
        if (b->size < payload_off + min_payload) {
            return false;
        }
        if (prev != nullptr) {
            const auto* p = reinterpret_cast<const std::uint8_t*>(prev);
            if (p + prev->size > raw) {
                return false;
            }
        }
        prev = b;
    }
    return true;
}

block_allocator::block* block_allocator::block_of(void* payload) const {
    return reinterpret_cast<block*>(static_cast<std::uint8_t*>(payload) - payload_off);
}

void block_allocator::insert_free(block* b) {
    block** link = &free_list_;
    block* prev = nullptr;
    while (*link != nullptr && *link < b) {
        prev = *link;
        link = &(*link)->next_free;
    }

    b->next_free = *link;
    *link = b;

    if (b->next_free != nullptr) {
        auto* next = b->next_free;
        auto* end = reinterpret_cast<std::uint8_t*>(b) + b->size;
        if (end == reinterpret_cast<std::uint8_t*>(next)) {
            b->size += next->size;
            b->next_free = next->next_free;
        }
    }

    if (prev != nullptr) {
        auto* end = reinterpret_cast<std::uint8_t*>(prev) + prev->size;
        if (end == reinterpret_cast<std::uint8_t*>(b)) {
            prev->size += b->size;
            prev->next_free = b->next_free;
        }
    }
}

void block_allocator::remove_free(block* b) {
    block** link = &free_list_;
    while (*link != nullptr) {
        if (*link == b) {
            *link = b->next_free;
            return;
        }
        link = &(*link)->next_free;
    }
}

void block_allocator::split(block* b, std::size_t want) {
    std::size_t total = payload_off + want;
    block* rest = reinterpret_cast<block*>(reinterpret_cast<std::uint8_t*>(b) + total);
    rest->size = b->size - total;
    rest->free = true;
    rest->next_free = nullptr;
    b->size = total;
    insert_free(rest);
}

}
