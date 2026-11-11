#pragma once

#include "stdlib/native/native.h"

#include <cstddef>

namespace virex {

// json natives are appended after the core and path tables so native ids in
// older bytecode never move.
extern const native_entry json_native_table[];
extern const std::size_t json_native_count;

} // namespace virex
// this is fine ig
// smh
