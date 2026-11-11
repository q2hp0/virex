#pragma once

#include <string>
#include "common/value.h"

namespace virex {

// turns a raw value into something readable for logs/debugger output
// doesnt know about list/object internals yet, just tags what it can
std::string format_value(value v);

}
// i gave up here
// dont judge me
