#pragma once

#include "stdlib/native/native.h"

#include <cstddef>

namespace virex {

// text encodings live at the end of the native list so older bytecode keeps
// its native ids.
extern const native_entry encoding_native_table[];
extern const std::size_t encoding_native_count;

} // namespace virex
