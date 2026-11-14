#include "stdlib/native/math/math_native.h"

#include "stdlib/native/crypto/random/random.h"
#include "stdlib/native/math/math_functions.h"
#include "stdlib/native/native_util.h"

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace virex {

namespace {

using native::real;
using native::want_int;
using native::want_list;
using native::want_real;

std::vector<double> number_list(native_context& ctx, value v, const char* what) {
    object_header* list = want_list(ctx, v, what);
    std::vector<double> out;
    out.reserve(list->length);
    for (std::uint32_t i = 0; i < list->length; ++i) {
        out.push_back(want_real(ctx, list_data(list)[i], what));
    }
    return out;
}

value n_gcd(native_context& ctx, const value* args, std::size_t) {
    return make_int(mathx::gcd(want_int(ctx, args[0], "math_gcd"),
                               want_int(ctx, args[1], "math_gcd")));
}

value n_lcm(native_context& ctx, const value* args, std::size_t) {
    bool overflow = false;
    const std::int64_t out =
        mathx::lcm(want_int(ctx, args[0], "math_lcm"),
                   want_int(ctx, args[1], "math_lcm"), overflow);
    if (overflow) {
        throw vm_error("math_lcm: result does not fit in an int", ctx.pc);
    }
    return make_int(out);
}

value n_factorial(native_context& ctx, const value* args, std::size_t) {
    std::int64_t out = 0;
    const std::int64_t n = want_int(ctx, args[0], "math_factorial");
    if (!mathx::factorial(n, out)) {
        throw vm_error("math_factorial expects 0 to 20", ctx.pc);
    }
    return make_int(out);
}

value n_is_prime(native_context& ctx, const value* args, std::size_t) {
    return make_int(mathx::is_prime(want_int(ctx, args[0], "math_is_prime"))
                        ? 1
                        : 0);
}

value n_next_prime(native_context& ctx, const value* args, std::size_t) {
    std::int64_t out = 0;
    if (!mathx::next_prime(want_int(ctx, args[0], "math_next_prime"), out)) {
        throw vm_error("math_next_prime: no larger prime fits in an int",
                       ctx.pc);
    }
    return make_int(out);
}

value n_asin(native_context& ctx, const value* args, std::size_t) {
    return real(ctx, std::asin(want_real(ctx, args[0], "math_asin")));
}

value n_acos(native_context& ctx, const value* args, std::size_t) {
    return real(ctx, std::acos(want_real(ctx, args[0], "math_acos")));
}

value n_atan(native_context& ctx, const value* args, std::size_t) {
    return real(ctx, std::atan(want_real(ctx, args[0], "math_atan")));
}

value n_log2(native_context& ctx, const value* args, std::size_t) {
    return real(ctx, std::log2(want_real(ctx, args[0], "math_log2")));
}

value n_log10(native_context& ctx, const value* args, std::size_t) {
    return real(ctx, std::log10(want_real(ctx, args[0], "math_log10")));
}

value n_deg(native_context& ctx, const value* args, std::size_t) {
    constexpr double factor = 180.0 / 3.14159265358979323846;
    return real(ctx, want_real(ctx, args[0], "math_deg") * factor);
}

value n_rad(native_context& ctx, const value* args, std::size_t) {
    constexpr double factor = 3.14159265358979323846 / 180.0;
    return real(ctx, want_real(ctx, args[0], "math_rad") * factor);
}

value n_clamp(native_context& ctx, const value* args, std::size_t) {
    const double x = want_real(ctx, args[0], "math_clamp");
    const double low = want_real(ctx, args[1], "math_clamp");
    const double high = want_real(ctx, args[2], "math_clamp");
    if (high < low) {
        throw vm_error("math_clamp expects low <= high", ctx.pc);
    }
    const double out = x < low ? low : (x > high ? high : x);
    if (is_int(args[0]) && is_int(args[1]) && is_int(args[2])) {
        return make_int(static_cast<std::int64_t>(out));
    }
    return real(ctx, out);
}

value n_lerp(native_context& ctx, const value* args, std::size_t) {
    const double a = want_real(ctx, args[0], "math_lerp");
    const double b = want_real(ctx, args[1], "math_lerp");
    const double t = want_real(ctx, args[2], "math_lerp");
    return real(ctx, a + (b - a) * t);
}

value n_mean(native_context& ctx, const value* args, std::size_t) {
    return real(ctx, mathx::mean(number_list(ctx, args[0], "math_mean")));
}

value n_median(native_context& ctx, const value* args, std::size_t) {
    return real(ctx, mathx::median(number_list(ctx, args[0], "math_median")));
}

value n_variance(native_context& ctx, const value* args, std::size_t) {
    return real(ctx,
                mathx::variance(number_list(ctx, args[0], "math_variance")));
}

value n_stddev(native_context& ctx, const value* args, std::size_t) {
    return real(ctx, mathx::stddev(number_list(ctx, args[0], "math_stddev")));
}

value n_random(native_context& ctx, const value*, std::size_t) {
    std::uint64_t pick = 0;
    // 2^53 is the largest power of two a double represents exactly, so the
    // division below cannot round a result up to 1.0.
    if (!crypto::random_below((1ull << 53), pick)) {
        throw vm_error("math_random: no entropy available", ctx.pc);
    }
    return real(ctx, static_cast<double>(pick) /
                         static_cast<double>(1ull << 53));
}

value n_random_int(native_context& ctx, const value* args, std::size_t) {
    const std::int64_t low = want_int(ctx, args[0], "math_random_int");
    const std::int64_t high = want_int(ctx, args[1], "math_random_int");
    if (high < low) {
        throw vm_error("math_random_int expects min <= max", ctx.pc);
    }
    const std::uint64_t span =
        static_cast<std::uint64_t>(high) - static_cast<std::uint64_t>(low) + 1;
    std::uint64_t pick = 0;
    if (!crypto::random_below(span, pick)) {
        throw vm_error("math_random_int: no entropy available", ctx.pc);
    }
    return make_int(static_cast<std::int64_t>(static_cast<std::uint64_t>(low) +
                                              pick));
}

} // namespace

const native_entry math_native_table[] = {
    {"math_gcd", 2, n_gcd},
    {"math_lcm", 2, n_lcm},
    {"math_factorial", 1, n_factorial},
    {"math_is_prime", 1, n_is_prime},
    {"math_next_prime", 1, n_next_prime},
    {"math_asin", 1, n_asin},
    {"math_acos", 1, n_acos},
    {"math_atan", 1, n_atan},
    {"math_log2", 1, n_log2},
    {"math_log10", 1, n_log10},
    {"math_deg", 1, n_deg},
    {"math_rad", 1, n_rad},
    {"math_clamp", 3, n_clamp},
    {"math_lerp", 3, n_lerp},
    {"math_mean", 1, n_mean},
    {"math_median", 1, n_median},
    {"math_variance", 1, n_variance},
    {"math_stddev", 1, n_stddev},
    {"math_random", 0, n_random},
    {"math_random_int", 2, n_random_int},
};

const std::size_t math_native_count =
    sizeof(math_native_table) / sizeof(math_native_table[0]);

} // namespace virex
