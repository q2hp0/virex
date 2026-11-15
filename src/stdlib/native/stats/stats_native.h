#pragma once

#include "stdlib/native/native.h"

#include <cstddef>

namespace virex {

// descriptive statistics over numeric lists. population variance is used
// throughout, matching math_variance, and percentiles interpolate between the
// closest ranks. empty input raises because a summary of nothing is a bug.
extern const native_entry stats_native_table[];
extern const std::size_t stats_native_count;

} // namespace virex
