#pragma once

#include "stdlib/native/native.h"

#include <cstddef>

namespace virex {

// spherical geometry helpers and geohash text encoding. latitude is measured
// in degrees from -90 to 90, longitude in degrees from -180 to 180, and every
// distance is in meters on a sphere with the mean earth radius.
extern const native_entry geo_native_table[];
extern const std::size_t geo_native_count;

} // namespace virex
