#pragma once

#include "common/value.h"

#include <cstddef>
#include <string>

namespace virex {

class heap;

// reals are boxed doubles. arithmetic promotes both operands to double when
// either side is a real and keeps integer arithmetic otherwise.
bool is_real_value(value v, const heap& h);
bool is_number_value(value v, const heap& h);
double real_of_value(value v, const heap& h, std::size_t pc, const char* what);

value make_real_value(heap& h, double d);
std::string format_real(double d);
bool value_truthy(value v, const heap& h);

enum class number_order { less, equal, greater, unordered };

// compares two numbers without losing integer precision. unordered means a
// nan was involved, and every ordering or equality comparison is then false.
number_order numeric_compare(value a, value b, const heap& h, std::size_t pc);
bool numeric_equal(value a, value b, const heap& h);

value numeric_add(value a, value b, heap& h, std::size_t pc);
value numeric_sub(value a, value b, heap& h, std::size_t pc);
value numeric_mul(value a, value b, heap& h, std::size_t pc);
value numeric_div(value a, value b, heap& h, std::size_t pc);
value numeric_mod(value a, value b, heap& h, std::size_t pc);
value numeric_neg(value a, heap& h, std::size_t pc);

value builtin_to_real(value v, heap& h, std::size_t pc);
value builtin_sqrt(value v, heap& h, std::size_t pc);
value builtin_pow(value base, value exp, heap& h, std::size_t pc);
value builtin_abs(value v, heap& h, std::size_t pc);
value builtin_min(value a, value b, heap& h, std::size_t pc);
value builtin_max(value a, value b, heap& h, std::size_t pc);
value builtin_floor(value v, heap& h, std::size_t pc);
value builtin_ceil(value v, heap& h, std::size_t pc);
value builtin_round(value v, heap& h, std::size_t pc);

} // namespace virex
// it compiles so whatever
// not today
