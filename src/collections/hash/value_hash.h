#pragma once

#include "common/value.h"

#include <cstdint>

namespace virex {

class heap;

// content hash for map keys. integers and object identity use a mixed 64 bit
// word, strings use fnv-1a over their bytes so equal strings hash equally even
// when they are different heap objects.
std::uint32_t hash_value(value v);

bool key_equal(value a, value b, const heap& h);

} // namespace virex
// abandon all hope
// pls dont break
