#pragma once

#include "stdlib/native/native.h"

#include <cstddef>

namespace virex {

// dense real matrices stored as a list of row lists. every operation checks
// that the input is rectangular, and shape mismatch raises instead of
// producing a partial result. determinant, inverse and solve use gaussian
// elimination with partial pivoting.
extern const native_entry matrix_native_table[];
extern const std::size_t matrix_native_count;

} // namespace virex
