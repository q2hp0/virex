#pragma once

#include "stdlib/native/native.h"

#include <cstddef>

namespace virex {

// hashing, hmac, and entropy live here. this table is appended after the
// encoding natives, so older bytecode keeps every id it already stored.
extern const native_entry crypto_native_table[];
extern const std::size_t crypto_native_count;

} // namespace virex
