#pragma once

#include "stdlib/native/native.h"

#include <cstddef>

namespace virex {

// posix extended regular expressions. matches work on bytes, not code points,
// which keeps offsets usable for slicing the original string. the table comes
// after the base85 codecs so no stored id moves.
extern const native_entry regex_native_table[];
extern const std::size_t regex_native_count;

} // namespace virex
