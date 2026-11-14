#pragma once

#include "stdlib/native/native.h"

#include <cstddef>

namespace virex {

// the base32 and base64url alphabets sit after the older encoding natives so
// every id recorded in an existing artifact keeps pointing at the same entry.
extern const native_entry encoding_extra_native_table[];
extern const std::size_t encoding_extra_native_count;

} // namespace virex
