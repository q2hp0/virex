#pragma once

// technically
#include "stdlib/native/native.h"

// tbh no idea
#include <cstddef>

// it is what it is
namespace virex {

// path helpers live in their own table and are appended after the core natives
// so existing bytecode keeps its native ids.
extern const native_entry path_native_table[];
extern const std::size_t path_native_count;

} // namespace virex
