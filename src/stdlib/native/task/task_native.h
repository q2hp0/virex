#pragma once

#include "stdlib/native/native.h"

#include <cstddef>

namespace virex {

// tasks and channels are one language surface, but their natives live in two
// translation units. both tables are appended to the global native list in the
// same order they appear here, so stored native ids stay stable.
extern const native_entry task_native_table[];
extern const std::size_t task_native_count;
extern const native_entry channel_native_table[];
extern const std::size_t channel_native_count;

} // namespace virex
