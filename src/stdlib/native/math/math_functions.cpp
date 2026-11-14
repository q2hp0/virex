#include "stdlib/native/math/math_functions.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace virex {
namespace mathx {

std::int64_t gcd(std::int64_t a, std::int64_t b) {
    std::uint64_t x = a < 0 ? static_cast<std::uint64_t>(-(a + 1)) + 1
                            : static_cast<std::uint64_t>(a);
    std::uint64_t y = b < 0 ? static_cast<std::uint64_t>(-(b + 1)) + 1
                            : static_cast<std::uint64_t>(b);
    while (y != 0) {
        const std::uint64_t t = x % y;
        x = y;
        y = t;
    }
    return static_cast<std::int64_t>(x);
}

std::int64_t lcm(std::int64_t a, std::int64_t b, bool& overflow) {
    overflow = false;
    if (a == 0 || b == 0) {
        return 0;
    }
    const std::int64_t factor = gcd(a, b);
    const std::int64_t left = a / factor;
    if (left != 0 &&
        (b > 0 ? left > std::numeric_limits<std::int64_t>::max() / b
               : left < std::numeric_limits<std::int64_t>::min() / b)) {
        overflow = true;
        return 0;
    }
    return left * b;
}

bool factorial(std::int64_t n, std::int64_t& out) {
    if (n < 0 || n > 20) {
        return false;
    }
    std::int64_t value = 1;
    for (std::int64_t i = 2; i <= n; ++i) {
        value *= i;
    }
    out = value;
    return true;
}

bool is_prime(std::int64_t n) {
    if (n < 2) {
        return false;
    }
    if ((n & 1) == 0) {
        return n == 2;
    }
    for (std::int64_t d = 3; d <= n / d; d += 2) {
        if (n % d == 0) {
            return false;
        }
    }
    return true;
}

bool next_prime(std::int64_t n, std::int64_t& out) {
    if (n < 2) {
        out = 2;
        return true;
    }
    std::int64_t candidate = (n & 1) == 0 ? n + 1 : n + 2;
    while (candidate > n) {
        if (is_prime(candidate)) {
            out = candidate;
            return true;
        }
        if (candidate > std::numeric_limits<std::int64_t>::max() - 2) {
            return false;
        }
        candidate += 2;
    }
    return false;
}

double mean(const std::vector<double>& values) {
    if (values.empty()) {
        return 0.0;
    }
    double total = 0.0;
    for (double v : values) {
        total += v;
    }
    return total / static_cast<double>(values.size());
}

double median(std::vector<double> values) {
    if (values.empty()) {
        return 0.0;
    }
    std::sort(values.begin(), values.end());
    const std::size_t middle = values.size() / 2;
    if (values.size() % 2 == 1) {
        return values[middle];
    }
    return (values[middle - 1] + values[middle]) / 2.0;
}

double variance(const std::vector<double>& values) {
    if (values.empty()) {
        return 0.0;
    }
    const double m = mean(values);
    double total = 0.0;
    for (double v : values) {
        const double d = v - m;
        total += d * d;
    }
    return total / static_cast<double>(values.size());
}

double stddev(const std::vector<double>& values) {
    return std::sqrt(variance(values));
}

} // namespace mathx
} // namespace virex
