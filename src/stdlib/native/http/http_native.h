#pragma once

#include "stdlib/native/native.h"

#include <cstddef>

namespace virex {

// a deliberately small http client over plain tcp. there is no tls here and
// no plan to grow one without a reviewed crypto library.
extern const native_entry http_native_table[];
extern const std::size_t http_native_count;

} // namespace virex
