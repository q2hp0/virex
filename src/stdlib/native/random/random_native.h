#pragma once

#include "stdlib/native/native.h"

#include <cstddef>

namespace virex {

// deterministic pseudo random helpers, separate from the cryptographic
// randomness in crypto. state is thread local.
extern const native_entry random_native_table[];
extern const std::size_t random_native_count;

} // namespace virex
