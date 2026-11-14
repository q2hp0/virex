#include "test_harness.h"

#include "stdlib/native/eval.h"

void test_native_math() {
    require_eq(native_test::eval_int(
                   "fn main() { return math_gcd(24, 36) == 12 && "
                   "math_lcm(4, 6) == 12; }\n"),
               1, "gcd and lcm agree on small numbers");

    require_eq(native_test::eval_int(
                   "fn main() { return math_factorial(5) == 120 && "
                   "math_factorial(0) == 1; }\n"),
               1, "factorial starts at one");

    require_eq(native_test::eval_int(
                   "fn main() { return math_is_prime(97) == 1 && "
                   "math_is_prime(1) == 0 && math_is_prime(100) == 0; }\n"),
               1, "prime test rejects one and composites");

    require_eq(native_test::eval_int(
                   "fn main() { return math_next_prime(10) == 11 && "
                   "math_next_prime(11) == 13; }\n"),
               1, "next prime is strictly larger");

    require_str(native_test::eval_output(
                    "fn main() {\n"
                    "  print(math_mean([1, 2, 3, 4]));\n"
                    "  print(math_median([3, 1, 2]));\n"
                    "  print(math_variance([2, 4, 4, 4, 5, 5, 7, 9]));\n"
                    "  print(math_stddev([2, 4, 4, 4, 5, 5, 7, 9]));\n"
                    "}\n"),
                "2.5\n2.0\n4.0\n2.0\n",
                "summary statistics match their definitions");

    require_eq(native_test::eval_int(
                   "fn main() { return math_clamp(5, 1, 3) == 3 && "
                   "math_clamp(-2, 0, 10) == 0 && math_clamp(4, 0, 10) == 4; }\n"),
               1, "clamp keeps values inside the bounds");

    require_eq(native_test::eval_int(
                   "fn main() { return math_lerp(0, 10, 0.5) == 5.0 && "
                   "math_lerp(10, 0, 0.25) == 7.5; }\n"),
               1, "lerp walks the range linearly");

    require_eq(native_test::eval_int(
                   "fn main() { return math_deg(pi()) == 180.0 && "
                   "math_rad(180) > 3.14159 && math_rad(180) < 3.1416; }\n"),
               1, "degree and radian conversions round trip");

    require_eq(native_test::eval_int(
                   "fn main() { return math_asin(1) > 1.57 && "
                   "math_asin(1) < 1.58 && math_acos(1) == 0.0; }\n"),
               1, "inverse trig returns the expected angles");

    require_eq(native_test::eval_int(
                   "fn main() { return math_log2(8) == 3.0 && "
                   "math_log10(1000) > 2.99 && math_log10(1000) < 3.01; }\n"),
               1, "log helpers use the expected bases");

    require_eq(native_test::eval_int(
                   "fn main() { let r = math_random(); "
                   "return r >= 0.0 && r < 1.0; }\n"),
               1, "math_random stays in the half open unit range");

    require_eq(native_test::eval_int(
                   "fn main() { let n = math_random_int(4, 4); "
                   "return n == 4; }\n"),
               1, "random int honours an exact range");

    require(native_test::run_fails("fn main() { math_factorial(21); }\n"),
            "factorial rejects values that overflow");
    require(native_test::run_fails("fn main() { math_median([]); }\n"),
            "median rejects an empty list");
}
