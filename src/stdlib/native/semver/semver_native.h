#pragma once

#include "stdlib/native/native.h"

#include <cstddef>

namespace virex {

// semantic version parsing and ordering. a version is accepted as text or as
// the map returned by semver_parse.
extern const native_entry semver_native_table[];
extern const std::size_t semver_native_count;

} // namespace virex
