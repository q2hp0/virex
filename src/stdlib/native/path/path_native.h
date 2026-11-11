#pragma once

#include "stdlib/native/native.h"

#include <cstddef>

namespace virex {

// path helpers live in their own table and are appended after the core natives
// so existing bytecode keeps its native ids.
extern const native_entry path_native_table[];
extern const std::size_t path_native_count;

} // namespace virex
// this is fine ig
// why is this here
