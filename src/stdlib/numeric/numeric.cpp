#include "stdlib/numeric/numeric.h"

#include "common/error.h"
#include "gc/heap/heap.h"

#include <array>
#include <cerrno>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <string>

namespace virex {

namespace {

constexpr double int_min_real = -4611686018427387904.0;
constexpr double int_limit_real = 4611686018427387904.0;
constexpr std::int64_t int_min_value = -(1LL << 62);

std::int64_t checked_real_to_int(double d, std::size_t pc, const char* what) {
    if (!std::isfinite(d) || d < int_min_real || d >= int_limit_real) {
        throw vm_error(std::string(what) + " real is out of int range", pc);
    }
    return static_cast<std::int64_t>(d);
}

void numeric_pair(value a, value b, const heap& h, std::size_t pc,
                  const char* what, double& x, double& y) {
    if (!is_number_value(a, h) || !is_number_value(b, h)) {
        throw vm_error(std::string(what) + " expects numbers", pc);
    }
    x = real_of_value(a, h, pc, what);
    y = real_of_value(b, h, pc, what);
}

}

bool is_real_value(value v, const heap& h) {
    const object_header* o = h.object_of(v);
    return o != nullptr && o->kind == obj_kind::real;
}

bool is_number_value(value v, const heap& h) {
    return is_int(v) || is_real_value(v, h);
}

double real_of_value(value v, const heap& h, std::size_t pc, const char* what) {
    if (is_int(v)) {
        return static_cast<double>(int_of(v));
    }
    const object_header* o = h.object_of(v);
    if (o == nullptr || o->kind != obj_kind::real) {
        throw vm_error(std::string(what) + " expects numbers", pc);
    }
    return *real_data(o);
}

value make_real_value(heap& h, double d) {
    return make_obj(h.alloc_real(d));
}

std::string format_real(double d) {
    if (std::isnan(d)) {
        return "nan";
    }
    if (std::isinf(d)) {
        return d < 0 ? "-inf" : "inf";
    }
    std::array<char, 64> buf{};
    auto res = std::to_chars(buf.data(), buf.data() + buf.size(), d);
    std::string out(buf.data(), static_cast<std::size_t>(res.ptr - buf.data()));
    // Keep the .0 on whole-valued doubles; otherwise 2.0 walks out looking like an integer.
    if (out.find('.') == std::string::npos &&
        out.find('e') == std::string::npos &&
        out.find('E') == std::string::npos) {
        out += ".0";
    }
    return out;
}

// null and numeric zero are false; everything else gets the green light
bool value_truthy(value v, const heap& h) {
    if (is_null(v)) {
        return false;
    }
    if (is_int(v)) {
        return int_of(v) != 0;
    }
    if (is_real_value(v, h)) {
        return *real_data(h.object_of(v)) != 0.0;
    }
    return true;
}

namespace {

constexpr double int_span = 4611686018427387904.0;

// compares an int with a double exactly. 2^62 and beyond are outside the int
// range, and trunc keeps the integral part so the cast is always defined.
int int_real_order(std::int64_t i, double d) {
    if (std::isnan(d)) {
        return 2;
    }
    if (d >= int_span) {
        return -1;
    }
    if (d < -int_span) {
        return 1;
    }
    double t = std::trunc(d);
    std::int64_t ti = static_cast<std::int64_t>(t);
    if (i < ti) {
        return -1;
    }
    if (i > ti) {
        return 1;
    }
    if (d > t) {
        return -1;
    }
    if (d < t) {
        return 1;
    }
    return 0;
}

number_order order_from_int(int c) {
    if (c < 0) {
        return number_order::less;
    }
    if (c > 0 && c != 2) {
        return number_order::greater;
    }
    if (c == 2) {
        return number_order::unordered;
    }
    return number_order::equal;
}

}

number_order numeric_compare(value a, value b, const heap& h, std::size_t pc) {
    if (is_int(a) && is_int(b)) {
        std::int64_t x = int_of(a);
        std::int64_t y = int_of(b);
        return x < y ? number_order::less
                     : (x > y ? number_order::greater : number_order::equal);
    }
    if (!is_number_value(a, h) || !is_number_value(b, h)) {
        throw vm_error("compare expects numbers", pc);
    }
    if (is_int(a)) {
        return order_from_int(int_real_order(int_of(a),
                                            *real_data(h.object_of(b))));
    }
    if (is_int(b)) {
        int c = int_real_order(int_of(b), *real_data(h.object_of(a)));
        if (c == 2) {
            return number_order::unordered;
        }
        return order_from_int(-c);
    }
    double x = *real_data(h.object_of(a));
    double y = *real_data(h.object_of(b));
    if (std::isnan(x) || std::isnan(y)) {
        return number_order::unordered;
    }
    return x < y ? number_order::less
                 : (x > y ? number_order::greater : number_order::equal);
}

bool numeric_equal(value a, value b, const heap& h) {
    return numeric_compare(a, b, h, 0) == number_order::equal;
}

value numeric_add(value a, value b, heap& h, std::size_t pc) {
    if (is_int(a) && is_int(b)) {
        return a + b;
    }
    double x = 0;
    double y = 0;
    numeric_pair(a, b, h, pc, "add", x, y);
    return make_real_value(h, x + y);
}

value numeric_sub(value a, value b, heap& h, std::size_t pc) {
    if (is_int(a) && is_int(b)) {
        return a - b;
    }
    double x = 0;
    double y = 0;
    numeric_pair(a, b, h, pc, "sub", x, y);
    return make_real_value(h, x - y);
}

value numeric_mul(value a, value b, heap& h, std::size_t pc) {
    if (is_int(a) && is_int(b)) {
        std::uint64_t x = a >> 1;
        std::uint64_t y = b >> 1;
        return (x * y) << 1;
    }
    double x = 0;
    double y = 0;
    numeric_pair(a, b, h, pc, "mul", x, y);
    return make_real_value(h, x * y);
}

value numeric_div(value a, value b, heap& h, std::size_t pc) {
    if (is_int(a) && is_int(b)) {
        std::int64_t x = int_of(a);
        std::int64_t y = int_of(b);
        if (y == 0) {
            throw vm_error("division by zero", pc);
        }
        if (x == int_min_value && y == -1) {
            throw vm_error("integer overflow", pc);
        }
        return make_int(x / y);
    }
    double x = 0;
    double y = 0;
    numeric_pair(a, b, h, pc, "div", x, y);
    if (y == 0.0) {
        throw vm_error("division by zero", pc);
    }
    return make_real_value(h, x / y);
}

value numeric_mod(value a, value b, heap& h, std::size_t pc) {
    if (is_int(a) && is_int(b)) {
        std::int64_t x = int_of(a);
        std::int64_t y = int_of(b);
        if (y == 0) {
            throw vm_error("division by zero", pc);
        }
        if (x == int_min_value && y == -1) {
            return make_int(0);
        }
        return make_int(x % y);
    }
    double x = 0;
    double y = 0;
    numeric_pair(a, b, h, pc, "mod", x, y);
    if (y == 0.0) {
        throw vm_error("division by zero", pc);
    }
    return make_real_value(h, std::fmod(x, y));
}

value numeric_neg(value a, heap& h, std::size_t pc) {
    if (is_int(a)) {
        if (int_of(a) == int_min_value) {
            throw vm_error("integer overflow", pc);
        }
        return static_cast<value>(0) - a;
    }
    if (!is_real_value(a, h)) {
        throw vm_error("neg expects a number", pc);
    }
    return make_real_value(h, -*real_data(h.object_of(a)));
}

value builtin_to_real(value v, heap& h, std::size_t pc) {
    if (is_real_value(v, h)) {
        return v;
    }
    if (is_int(v)) {
        return make_real_value(h, static_cast<double>(int_of(v)));
    }
    if (is_null(v)) {
        return make_real_value(h, 0.0);
    }
    const object_header* o = h.object_of(v);
    if (o == nullptr || o->kind != obj_kind::string) {
        throw vm_error("float expects a number or string", pc);
    }
    std::string text(string_data(o), o->length);
    errno = 0;
    char* stop = nullptr;
    double d = std::strtod(text.c_str(), &stop);
    if (errno == ERANGE || stop == nullptr || *stop != '\0' ||
        !std::isfinite(d)) {
        throw vm_error("float cannot parse the string", pc);
    }
    return make_real_value(h, d);
}

value builtin_sqrt(value v, heap& h, std::size_t pc) {
    double x = real_of_value(v, h, pc, "sqrt");
    return make_real_value(h, std::sqrt(x));
}

value builtin_pow(value base, value exp, heap& h, std::size_t pc) {
    double x = 0;
    double y = 0;
    numeric_pair(base, exp, h, pc, "pow", x, y);
    return make_real_value(h, std::pow(x, y));
}

value builtin_abs(value v, heap& h, std::size_t pc) {
    if (is_int(v)) {
        if (int_of(v) == int_min_value) {
            throw vm_error("integer overflow", pc);
        }
        return int_of(v) < 0 ? static_cast<value>(0) - v : v;
    }
    double x = real_of_value(v, h, pc, "abs");
    return make_real_value(h, std::fabs(x));
}

value builtin_min(value a, value b, heap& h, std::size_t pc) {
    double x = 0;
    double y = 0;
    numeric_pair(a, b, h, pc, "min", x, y);
    return x <= y ? a : b;
}

value builtin_max(value a, value b, heap& h, std::size_t pc) {
    double x = 0;
    double y = 0;
    numeric_pair(a, b, h, pc, "max", x, y);
    return x >= y ? a : b;
}

value builtin_floor(value v, heap& h, std::size_t pc) {
    if (is_int(v)) {
        return v;
    }
    double x = real_of_value(v, h, pc, "floor");
    return make_int(checked_real_to_int(std::floor(x), pc, "floor"));
}

value builtin_ceil(value v, heap& h, std::size_t pc) {
    if (is_int(v)) {
        return v;
    }
    double x = real_of_value(v, h, pc, "ceil");
    return make_int(checked_real_to_int(std::ceil(x), pc, "ceil"));
}

value builtin_round(value v, heap& h, std::size_t pc) {
    if (is_int(v)) {
        return v;
    }
    double x = real_of_value(v, h, pc, "round");
    return make_int(checked_real_to_int(std::round(x), pc, "round"));
}

} // namespace virex
