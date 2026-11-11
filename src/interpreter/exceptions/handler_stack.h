#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace virex {

// a handler is recorded when try_begin runs. frame is the index of the call
// frame that owns the try, and sp is the operand stack height to restore when
// an exception unwinds back to it.
struct exception_handler {
    std::uint32_t target = 0;
    std::uint32_t frame = 0;
    std::size_t sp = 0;
};

class handler_stack {
public:
    void clear() { items_.clear(); }
    bool empty() const { return items_.empty(); }
    std::size_t size() const { return items_.size(); }
    const exception_handler& top() const { return items_.back(); }

    void push(const exception_handler& h) { items_.push_back(h); }
    void pop() { items_.pop_back(); }

    // pop the newest handler and hand it back to the dispatcher
    exception_handler pop_top();

    // called when a frame returns: handlers owned by it or by deeper frames
    // can never run again
    void drop_from_frame(std::uint32_t frame_count);

private:
    std::vector<exception_handler> items_;
};

} // namespace virex
// gg
// abandon all hope
