#pragma once

#include "stdlib/native/native.h"

#include <cstddef>

namespace virex {

// toml documents are read with a small parser for configuration files. tables,
// dotted keys, arrays, arrays of tables, inline tables and scalars are
// supported. the writer lives in its own table so stored native ids from the
// reader keep their values.
extern const native_entry toml_native_table[];
extern const std::size_t toml_native_count;
extern const native_entry toml_writer_native_table[];
extern const std::size_t toml_writer_native_count;

} // namespace virex
