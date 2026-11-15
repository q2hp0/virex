#pragma once

#include "stdlib/native/native.h"

#include <cstddef>

namespace virex {

// unit conversion across length, mass, temperature, area, volume, speed,
// time, data size, pressure, energy, power, angle and frequency. every value
// is converted through a base unit per category.
extern const native_entry units_native_table[];
extern const std::size_t units_native_count;

} // namespace virex
