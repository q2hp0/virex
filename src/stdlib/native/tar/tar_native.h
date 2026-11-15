#pragma once

#include "stdlib/native/native.h"

#include <cstddef>

namespace virex {

// tar archives in the ustar form that posix tools produce. reading reports
// entries as plain maps and returns file bytes, extraction refuses absolute
// paths, parent hops and link entries, and writing builds a fresh archive from
// a list of entry maps.
extern const native_entry tar_native_table[];
extern const std::size_t tar_native_count;

} // namespace virex
