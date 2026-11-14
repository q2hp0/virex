#pragma once

#include "stdlib/native/native.h"

#include <cstddef>

namespace virex {

// host network inventory: interfaces, their addresses, and the small service
// name database that sits in /etc/services.
extern const native_entry net_iface_native_table[];
extern const std::size_t net_iface_native_count;

} // namespace virex
