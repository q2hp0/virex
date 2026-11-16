#pragma once

#include "common/error.h"

#include <string>

namespace virex {
namespace errors {

// one line for an error that reached the top of the program. the native name
// and category are included only when they add information, so a plain runtime
// error stays as short as a language-level message.
std::string describe_uncaught(const vm_error& e, const std::string& name);

} // namespace errors
} // namespace virex
