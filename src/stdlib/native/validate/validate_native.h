#pragma once

#include "stdlib/native/native.h"

#include <cstddef>

namespace virex {

// format checks that return one or zero. these validate shape and checksum;
// they do not prove that an address exists or that a document is genuine.
extern const native_entry validate_native_table[];
extern const std::size_t validate_native_count;

} // namespace virex
