#pragma once

#include "stdlib/native/native.h"

#include <cstddef>

namespace virex {

// a read only toml parser for configuration files. tables, dotted keys,
// arrays, arrays of tables, inline tables and scalars are supported.
extern const native_entry toml_native_table[];
extern const std::size_t toml_native_count;

} // namespace virex
