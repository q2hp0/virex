#pragma once

#include "stdlib/native/native.h"

#include <cstddef>

namespace virex {

// tabular and config formats sit at the end of the native list, after the
// encoding extras, so stored ids never move.
extern const native_entry data_native_table[];
extern const std::size_t data_native_count;

} // namespace virex
