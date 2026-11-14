#include "interpreter/exceptions/handler_stack.h"

namespace virex {

exception_handler handler_stack::pop_top() {
    exception_handler h = items_.back();
    items_.pop_back();
    return h;
}

void handler_stack::drop_from_frame(std::uint32_t frame_count) {
    // handlers are popped from the back until one belongs to a frame that is still alive, so nested tries unwind in reverse
    while (!items_.empty() && items_.back().frame >= frame_count) {
        items_.pop_back();
    }
}

} // namespace virex
