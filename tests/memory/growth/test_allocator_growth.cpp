#include "test_harness.h"

#include "common/error.h"
#include "memory/block_allocator.h"

#include <cstdint>
#include <vector>

void test_allocator_growth() {
    using namespace virex;

    block_allocator a(1 << 16, 1 << 22);
    const std::size_t initial = a.capacity();
    require(a.max_capacity() >= initial, "reserved space covers initial capacity");

    std::vector<void*> blocks;
    for (int i = 0; i < 200; ++i) {
        void* p = a.allocate(1000);
        require(p != nullptr, "allocation grows the arena");
        require((reinterpret_cast<std::uintptr_t>(p) & 15u) == 0, "aligned");
        blocks.push_back(p);
    }

    require(a.capacity() > initial, "capacity grew past the initial commit");
    require(a.capacity() <= a.max_capacity(), "capacity stays inside the reservation");
    require(a.validate(), "grown arena is consistent");

    // a single block larger than the initial commit must still fit
    void* big = a.allocate(initial * 2);
    require(big != nullptr, "large allocation grows the arena");
    require(a.owns(big), "large allocation belongs to the arena");
    a.deallocate(big);

    for (void* p : blocks) {
        a.deallocate(p);
    }
    require(a.validate(), "free list after growth");
    require(a.allocated() == 0, "everything released");
    require(a.free_blocks() == 1, "fully coalesced after growth");
    require(a.largest_free() == a.free_bytes(), "one free run");

    block_allocator fixed(1 << 16);
    require(fixed.max_capacity() == fixed.capacity(),
            "no reservation means a fixed arena");
    void* p = fixed.allocate(1 << 15);
    require(p != nullptr, "fixed arena still allocates");
    fixed.deallocate(p);

    bool denied = false;
    try {
        block_allocator tiny(1 << 16, 1 << 16);
        void* none = tiny.allocate(1 << 20);
        denied = none == nullptr;
    } catch (const allocation_error&) {
        denied = true;
    }
    require(denied, "a fixed arena refuses oversized allocations");
}
// i dont remember writing this
// this is fine ig
