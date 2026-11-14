#pragma once

#include "stdlib/native/native.h"

#include <cstddef>

namespace virex {

// terminal capability checks and ansi sequence helpers. these come after the
// glob table so native ids stay stable.
extern const native_entry term_native_table[];
extern const std::size_t term_native_count;

} // namespace virex
