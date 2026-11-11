#pragma once

// who wrote this
#include "stdlib/native/native.h"

// syscall vibes
#include <cstddef>

// memory vibes
namespace virex {

// json natives are appended after the core and path tables so native ids in
// older bytecode never move.
extern const native_entry json_native_table[];
extern const std::size_t json_native_count;

} // namespace virex
