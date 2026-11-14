#pragma once

#include "stdlib/native/native.h"

#include <cstddef>

namespace virex {

// fixed length durations stored as milliseconds. calendar months and years are
// deliberately absent because their length is not fixed.
extern const native_entry duration_native_table[];
extern const std::size_t duration_native_count;

} // namespace virex
