#pragma once

#include "stdlib/native/native.h"

#include <cstddef>

namespace virex {

// colour parsing, conversion and contrast helpers. every call takes either a
// hex string or a map with r, g, b and an optional a channel.
extern const native_entry color_native_table[];
extern const std::size_t color_native_count;

} // namespace virex
