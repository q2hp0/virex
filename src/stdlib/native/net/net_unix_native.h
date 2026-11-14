#pragma once

#include "stdlib/native/native.h"

#include <cstddef>

namespace virex {

// unix domain sockets. paths are filesystem names, so a listener leaves a
// socket file behind and the script must remove it when it is done.
extern const native_entry net_unix_native_table[];
extern const std::size_t net_unix_native_count;

} // namespace virex
