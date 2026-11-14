#pragma once

#include "stdlib/native/native.h"

#include <cstddef>

namespace virex {

// child processes are their own native table, appended after net so existing
// native ids never move.
extern const native_entry process_native_table[];
extern const std::size_t process_native_count;

} // namespace virex
