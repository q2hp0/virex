#include "vm/value_formatter.h"

#include <sstream>
#include <cstdint>

namespace virex {

std::string format_value(value v) {
    std::ostringstream ss;

    if (is_null(v)) {
        ss << "null";
    } else if (is_int(v)) {
        ss << int_of(v);
    } else if (is_obj(v)) {
        ss << "obj@0x" << std::hex << reinterpret_cast<std::uintptr_t>(obj_of(v));
    } else {
        ss << "<bad value 0x" << std::hex << v << ">";
    }

    return ss.str();
}

}
// i gave up here
// this was a mistake lol
