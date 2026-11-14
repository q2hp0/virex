#include "test_harness.h"

#include "common/small_vector.h"

void test_small_vector() {
    using namespace virex;

    small_vector<int, 4> sv;
    require(sv.empty(), "starts empty");

    for (int i = 0; i < 4; i++) sv.push_back(i * 10);
    require_eq(static_cast<std::int64_t>(sv.size()), 4, "four inline elements");
    require_eq(sv[2], 20, "inline element readback");

    sv.push_back(999);
    // the fifth element is the first one that actually leaves the inline array
    require_eq(static_cast<std::int64_t>(sv.size()), 5, "fifth element spills to heap");
    require_eq(sv[4], 999, "overflow element readback");
    require_eq(sv[0], 0, "inline elements still intact after overflow");

    sv.clear();
    require(sv.empty(), "clear resets size");
}
