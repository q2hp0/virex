#pragma once

#include "stdlib/native/native.h"

#include <cstddef>

namespace virex {

// uuid text parsing, canonical formatting and raw byte conversion. the
// generator itself stays in crypto.uuid4.
extern const native_entry uuid_native_table[];
extern const std::size_t uuid_native_count;

} // namespace virex
