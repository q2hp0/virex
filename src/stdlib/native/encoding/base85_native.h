#pragma once

#include "stdlib/native/native.h"

#include <cstddef>

namespace virex {

// base85 codecs live in their own table at the very end of the native list,
// because the older encoding table is not last and adding entries there would
// shift every native id that follows it.
extern const native_entry base85_native_table[];
extern const std::size_t base85_native_count;

} // namespace virex
