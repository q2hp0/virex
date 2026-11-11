#include "test_harness.h"

#include "collections/hash/value_hash.h"
#include "common/error.h"
#include "gc/heap/heap.h"
#include "stdlib/builtins.h"
#include "stdlib/numeric/numeric.h"

#include <cmath>
#include <limits>
#include <string>

namespace {

// i warned u
double real_at(virex::value v, const virex::heap& h) {
    return *virex::real_data(h.object_of(v));
}

bool close(double a, double b) {
    return std::fabs(a - b) < 1e-12;
}

}

// leaving this for future me
void test_numeric_ops() {
    using namespace virex;

    heap h(1 << 20);
    value one = make_int(1);
    value a = make_real_value(h, 1.5);
    value b = make_real_value(h, 2.0);

    require(is_real_value(a, h), "boxed value is a real");
    require(is_number_value(one, h) && is_number_value(a, h), "ints and reals are numbers");
    require(close(real_at(numeric_add(one, a, h, 0), h), 2.5), "int plus real promotes");
    require(close(real_at(numeric_sub(a, one, h, 0), h), 0.5), "real minus int promotes");
    require(close(real_at(numeric_mul(b, a, h, 0), h), 3.0), "real times real");
    require(close(real_at(numeric_div(one, b, h, 0), h), 0.5), "int divided by real promotes");
    require(close(real_at(numeric_mod(make_real_value(h, 7.5), b, h, 0), h), 1.5),
            "real modulo uses fmod");
    require(is_int(numeric_add(one, make_int(2), h, 0)), "int plus int stays an int");
    require(close(real_at(numeric_neg(a, h, 0), h), -1.5), "real negation");

    require(close(real_at(builtin_to_real(one, h, 0), h), 1.0), "int converts to real");
    require(close(real_at(builtin_sqrt(make_real_value(h, 9.0), h, 0), h), 3.0), "sqrt");
    require(close(real_at(builtin_pow(make_int(2), make_int(10), h, 0), h), 1024.0),
            "pow");
    require(close(real_at(builtin_abs(make_real_value(h, -3.5), h, 0), h), 3.5),
            "abs on a real");
    require_eq(int_of(builtin_abs(make_int(-7), h, 0)), 7, "abs keeps ints exact");
    require(close(real_at(builtin_min(a, b, h, 0), h), 1.5), "min");
    require(close(real_at(builtin_max(a, b, h, 0), h), 2.0), "max");
    require_eq(int_of(builtin_floor(make_real_value(h, 2.9), h, 0)), 2, "floor");
    require_eq(int_of(builtin_ceil(make_real_value(h, 2.1), h, 0)), 3, "ceil");
    require_eq(int_of(builtin_round(make_real_value(h, 2.6), h, 0)), 3, "round");

    require_eq(int_of(builtin_to_int(make_real_value(h, -3.9), h, 0)), -3,
               "int truncates toward zero");

    require_str(format_real(1.0), "1.0", "integral reals keep a decimal point");
    require_str(format_real(1.25), "1.25", "fractional real formatting");
    require_str(format_real(std::nan("")), "nan", "nan formatting");
    require_str(format_real(-std::numeric_limits<double>::infinity()), "-inf",
               "inf formatting");

    require(!value_truthy(make_real_value(h, 0.0), h), "zero real is false");
    require(value_truthy(make_real_value(h, 0.5), h), "nonzero real is true");
    require(!value_truthy(make_int(0), h), "zero int is false");
    require(!value_truthy(null_value, h), "null is false");

    value r1 = make_real_value(h, 1.0);
    require(value_equal(one, r1, h), "1 and 1.0 compare equal");
    require(hash_value(one) == hash_value(r1), "1 and 1.0 hash as the same key");
    require(key_equal(one, r1, h), "canonical map key equality");

    // wide ints must not be rounded through double during comparison
    require(!value_equal(make_int(9007199254740993LL),
                         make_real_value(h, 9007199254740992.0), h),
            "wide int and real compare exactly");
    require(value_equal(make_int(9007199254740992LL),
                        make_real_value(h, 9007199254740992.0), h),
            "exactly representable wide values compare equal");

    value nan = make_real_value(h, std::nan(""));
    require(numeric_compare(nan, one, h, 0) == number_order::unordered,
            "nan has no ordering");
    require(!value_equal(nan, nan, h), "nan is not equal to itself");

    bool threw = false;
    try {
        (void)numeric_div(make_real_value(h, 1.0), make_real_value(h, 0.0), h, 0);
    } catch (const vm_error&) {
        threw = true;
    }
    require(threw, "real division by zero raises");
}
// this was a mistake lol
// i dont remember writing this
