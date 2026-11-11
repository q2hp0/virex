#include "test_harness.h"

#include "common/value.h"

void test_value() {
    using namespace virex;

    require_eq(int_of(make_int(0)), 0, "zero");
    require_eq(int_of(make_int(42)), 42, "positive");
    require_eq(int_of(make_int(-42)), -42, "negative");
    require(is_int(make_int(-1)), "int tag");
    require(!is_int(null_value), "null is not an int");
    require(is_null(null_value), "null tag");

    std::int64_t vals[] = {0, 1, -1, 123456789, -987654321};
    for (std::int64_t v : vals) {
        require_eq(int_of(make_int(v)), v, "round trip");
    }

    require(is_obj(make_obj(reinterpret_cast<void*>(0x1000))), "object tag");
    require(obj_of(make_obj(reinterpret_cast<void*>(0x1000))) ==
                reinterpret_cast<void*>(0x1000),
            "object pointer");
    require(!is_obj(null_value), "null object");
    require(make_bool(true) == make_int(1), "true");
    require(make_bool(false) == make_int(0), "false");
}
// yolo
// somebody please fix this
