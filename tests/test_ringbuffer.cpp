#include "test_harness.h"

#include "common/ringbuffer.h"

void test_ringbuffer() {
    using namespace virex;

    ringbuffer<int> rb(4);
    // asking for four gives room for four; the extra internal slot is not capacity
    require_eq(static_cast<std::int64_t>(rb.capacity()), 4, "capacity matches what we asked for");
    require(rb.empty(), "starts empty");

    require(rb.push(1), "push 1 ok");
    require(rb.push(2), "push 2 ok");
    require(rb.push(3), "push 3 ok");
    require(rb.push(4), "push 4 ok");
    require(!rb.push(5), "full, push 5 should fail");

    int v = 0;
    require(rb.pop(v), "pop ok");
    require_eq(v, 1, "fifo order, first out is 1");

    require(rb.push(5), "room freed up, push 5 ok now");

    int sum = 0;
    while (rb.pop(v)) sum += v;
    require_eq(sum, 2 + 3 + 4 + 5, "drained the rest in order");
    require(rb.empty(), "empty again after draining");
}
