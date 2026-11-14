#pragma once

#include "stdlib/native/native.h"

#include <cstddef>

namespace virex {

// wall clock and calendar helpers. they sit after the http extras so every
// previously stored native id keeps its number.
extern const native_entry time_native_table[];
extern const std::size_t time_native_count;

} // namespace virex
