#include "test_harness.h"

#include "interpreter/exceptions/handler_stack.h"

// here be dragons
void test_handler_stack() {
    using namespace virex;

    handler_stack hs;
    require(hs.empty(), "handler stack starts empty");

    hs.push(exception_handler{100, 0, 4});
    hs.push(exception_handler{200, 1, 7});
    require_eq(static_cast<std::int64_t>(hs.size()), 2, "handler stack size");
    require_eq(static_cast<std::int64_t>(hs.top().target), 200, "top target");
    require_eq(static_cast<std::int64_t>(hs.top().frame), 1, "top frame");
    require_eq(static_cast<std::int64_t>(hs.top().sp), 7, "top sp");

    exception_handler popped = hs.pop_top();
    require_eq(static_cast<std::int64_t>(popped.target), 200, "pop target");
    require_eq(static_cast<std::int64_t>(hs.size()), 1, "pop size");
    require_eq(static_cast<std::int64_t>(hs.top().target), 100, "next target");

    // returning from frame 1 drops the handler owned by it
    hs.push(exception_handler{300, 2, 9});
    hs.drop_from_frame(2);
    require_eq(static_cast<std::int64_t>(hs.size()), 1, "drop deeper frames");
    require_eq(static_cast<std::int64_t>(hs.top().target), 100,
               "outer handler survives");

    hs.drop_from_frame(1);
    require_eq(static_cast<std::int64_t>(hs.size()), 1,
               "outer frame handler survives");
    hs.drop_from_frame(0);
    require(hs.empty(), "drop own frame");

    // a handler exactly at the boundary is removed as well
    hs.push(exception_handler{400, 0, 1});
    hs.push(exception_handler{500, 1, 2});
    hs.drop_from_frame(1);
    require_eq(static_cast<std::int64_t>(hs.size()), 1, "boundary drop");
    require_eq(static_cast<std::int64_t>(hs.top().target), 400,
               "boundary keeps outer");

    hs.clear();
    require(hs.empty(), "clear empties handler stack");
}
// makes no sense but ok
// oops
