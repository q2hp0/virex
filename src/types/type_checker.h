#pragma once

#include "common/value.h"

#include <string>

namespace virex {

class heap;
struct program;

namespace types {

struct check_result {
    bool ok = true;
    // complete wording for a failed check. the empty string when ok is true.
    std::string message;
};

// validates one value against an encoded descriptor. this runs at annotated
// boundaries: parameter entry, return, local storage, and record writes.
check_result check_value(value v, const std::string& encoded,
                         const program& p, heap& h);

// the name a diagnostic should use for a value's runtime shape.
std::string value_type_name(value v, heap& h);

} // namespace types
} // namespace virex
