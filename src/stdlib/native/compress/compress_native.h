#pragma once

#include "stdlib/native/native.h"

#include <cstddef>

namespace virex {

// raw deflate streams plus the zlib and gzip containers around them. the
// compress side takes an optional level from zero to nine and the decompress
// side verifies the trailer checksum and rejects trailing bytes.
extern const native_entry compress_native_table[];
extern const std::size_t compress_native_count;

} // namespace virex
