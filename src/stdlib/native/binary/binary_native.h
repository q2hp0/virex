#pragma once

#include "stdlib/native/native.h"

#include <cstddef>

namespace virex {

// binary packing with a compact format string. the default byte order is
// little endian; a leading < or > overrides it.
extern const native_entry binary_native_table[];
extern const std::size_t binary_native_count;

} // namespace virex
