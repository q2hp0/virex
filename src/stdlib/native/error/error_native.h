#pragma once

#include "stdlib/native/native.h"

#include <cstddef>

namespace virex {

// error objects are plain maps, so the language needs a small set of readers
// to go with throw and catch. the table is appended last because stored native
// ids in bytecode are positional.
extern const native_entry error_native_table[];
extern const std::size_t error_native_count;

} // namespace virex
