#include "memory/block_allocator.h"

#include "common/error.h"
#include "memory/sys_mem.h"

#include <algorithm>
#include <limits>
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

block_allocator::block_allocator(std::size_t bytes, std::size_t max_bytes) {
    if (bytes < payload_off + min_payload) {
        bytes = payload_off + min_payload;
    }
    std::size_t committed = round_page(bytes);
    reserved_ = max_bytes > committed ? round_page(max_bytes) : committed;

    if (reserved_ == committed) {
        base_ = static_cast<std::uint8_t*>(vx_mem_map(reserved_));
    } else {
        base_ = static_cast<std::uint8_t*>(vx_mem_reserve(reserved_));
        if (base_ != nullptr && vx_mem_commit(base_, committed) != 0) {
            vx_mem_unmap(base_, reserved_);
            base_ = nullptr;
        }
    }
    if (base_ == nullptr) {
        throw allocation_error("cannot map heap");
    }
    capacity_ = committed;

    // the whole committed arena starts as one free block, so the first request
    // splits it and the free list begins with a single entry to search
    block* first = reinterpret_cast<block*>(base_);
    first->size = capacity_;
    first->next_free = nullptr;
    first->free = true;
    free_list_ = first;
}

block_allocator::~block_allocator() {
    if (base_ != nullptr) {
        vx_mem_unmap(base_, reserved_);
        base_ = nullptr;
        capacity_ = 0;
        reserved_ = 0;
        free_list_ = nullptr;
    }
}

bool block_allocator::grow_for(std::size_t want) {
    if (capacity_ >= reserved_) {
        return false;
    }
    const std::size_t overhead = payload_off + min_payload;
    if (want > std::numeric_limits<std::size_t>::max() - overhead - payload_off) {
        return false;
    }
    std::size_t need = payload_off + want + overhead;
    if (need > reserved_ - capacity_) {
        need = reserved_ - capacity_;
    }
    // growth commits at least a megabyte even when a four byte allocation asked,
    // because a system call per tiny commit was worse than the wasted pages
    std::size_t step = std::max<std::size_t>(need, 1u << 20);
    std::size_t target = capacity_ + step;
    if (target < capacity_ || target > reserved_) {
        target = capacity_ + need;
    }
    target = round_page(target);
    if (target > reserved_) {
        target = reserved_;
    }
    if (target <= capacity_ || target - capacity_ < overhead) {
        return false;
    }
    if (vx_mem_commit(base_ + capacity_, target - capacity_) != 0) {
        return false;
    }

    block* fresh = reinterpret_cast<block*>(base_ + capacity_);
    fresh->size = target - capacity_;
    fresh->next_free = nullptr;
    fresh->free = true;
    capacity_ = target;
    insert_free(fresh);
    return true;
}

// first look for a block that can actually fit the request. pretty reasonable starting point.
// a smaller block does not become bigger just because we really need it to.
void* block_allocator::allocate(std::size_t bytes) {
    std::size_t want = align16(std::max<std::size_t>(bytes, 1));

    block* prev = nullptr;
    block* b = free_list_;
    // the scan restarts from the head after a grow, since inserting the new block
    // may have coalesced it with a block the scan already walked past
    while (true) {
        prev = nullptr;
        b = free_list_;
        while (b != nullptr) {
            if (b->size >= payload_off + want) {
                break;
            }
            prev = b;
            b = b->next_free;
        }
        if (b != nullptr) {
            break;
        }
        // The free list ran out of candidates, not necessarily the reserved arena. Ask the OS before giving up.
        // no fit in the committed area, so ask for more pages before giving up.
        // if the arena cannot grow either, then yeah, we are out of options.
        if (!grow_for(want)) {
            return nullptr;
        }
    }

    if (prev == nullptr) {
        free_list_ = b->next_free;
    } else {
        prev->next_free = b->next_free;
    }
    b->next_free = nullptr;
    b->free = false;

    std::size_t total = payload_off + want;
    // a remainder is only split off when it can hold a header plus the minimum
    // payload, otherwise the fragment is too small to ever be handed out again
    if (b->size >= total + payload_off + min_payload) {
        block* rest = reinterpret_cast<block*>(reinterpret_cast<std::uint8_t*>(b) + total);
        rest->size = b->size - total;
        rest->free = true;
        rest->next_free = nullptr;
        b->size = total;
        insert_free(rest);
    }

    // the header is not payload, so the accounting only counts what the caller can use
    used_ += b->size - payload_off;
    return reinterpret_cast<std::uint8_t*>(b) + payload_off;
}

void block_allocator::deallocate(void* ptr) {
    if (ptr == nullptr) {
        return;
    }
    // an address is not automatically ours just because someone passed it here.
    // check ownership before touching the header; memory corruption is already annoying enough.
    if (!owns(ptr)) {
        throw allocation_error("free outside heap");
    }
    block* b = block_of(ptr);
    if (b->free) {
        throw allocation_error("double free");
    }
    // the pointer has to be the payload of its own block, so freeing an interior
    // address is rejected instead of quietly corrupting the block header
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
    // insertion walks until the address order is right, because the merge below
    // only looks at immediate neighbours and assumes the list is sorted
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
