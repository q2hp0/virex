#pragma once

#include "stdlib/native/native.h"

#include <cstddef>

namespace virex {

// url, message and server side helpers. the table is appended after the client
// natives so old artifacts keep every id they stored.
extern const native_entry http_extra_native_table[];
extern const std::size_t http_extra_native_count;

} // namespace virex
