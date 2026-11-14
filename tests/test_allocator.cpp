#include "test_harness.h"

#include "common/error.h"
#include "memory/block_allocator.h"

#include <cstdint>

void test_allocator() {
    using namespace virex;

    block_allocator a(1 << 20);
    void* p1 = a.allocate(100);
    void* p2 = a.allocate(300);
    void* p3 = a.allocate(17);

    require(p1 != nullptr && p2 != nullptr && p3 != nullptr, "allocations");
    require(p1 != p2 && p2 != p3 && p1 != p3, "unique blocks");
    require((reinterpret_cast<std::uintptr_t>(p1) & 15u) == 0, "align 1");
    require((reinterpret_cast<std::uintptr_t>(p2) & 15u) == 0, "align 2");
    require((reinterpret_cast<std::uintptr_t>(p3) & 15u) == 0, "align 3");
    require(a.owns(p1) && a.owns(p2) && a.owns(p3), "owns");
    require(a.allocated() >= 417, "allocated bytes");

    a.deallocate(p2);
    a.deallocate(p1);
    a.deallocate(p3);
    require(a.validate(), "free list");
    require(a.free_blocks() == 1, "fully coalesced");
    require(a.allocated() == 0, "nothing allocated");
    require(a.largest_free() == a.free_bytes(), "one free run");

    void* again = a.allocate(64);
    require(again == p1, "reuse first block");
    a.deallocate(again);

    // The happy path already coalesced; now we ask the allocator to reject a double free on purpose.
    // normal allocation was boring. now try freeing the same block twice.
    // if the allocator accepts this, it can hand in its badge.
    bool double_free = false;
    try {
        a.deallocate(p1);
    } catch (const allocation_error&) {
        double_free = true;
    }
    require(double_free, "double free rejected");

    block_allocator small(1024);
    require(small.allocate(4096) == nullptr, "too large");
    void* one = small.allocate(512);
    require(one != nullptr, "small allocation");
    small.deallocate(one);
}
