#pragma once

#include "stdlib/native/native.h"

#include <cstddef>

namespace virex {

// socket knobs and lifecycle calls. the table is appended after every table
// that shipped before it, so native ids written into bytecode stay put.
extern const native_entry net_options_native_table[];
extern const std::size_t net_options_native_count;

} // namespace virex
