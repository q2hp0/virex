#pragma once

#include "stdlib/native/native.h"

#include <cstddef>

namespace virex {

// shell style matching, filtering and path expansion. the table is appended
// after the time helpers, so older native ids do not move.
extern const native_entry glob_native_table[];
extern const std::size_t glob_native_count;

} // namespace virex
