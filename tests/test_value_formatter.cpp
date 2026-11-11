#include "test_harness.h"

#include "vm/value_formatter.h"
#include <string>

void test_value_formatter() {
    using namespace virex;

    require_str(format_value(null_value), "null", "null formats as null");
    require_str(format_value(make_int(42)), "42", "positive int formats plainly");
    require_str(format_value(make_int(-7)), "-7", "negative int formats plainly");

    value obj = make_obj(reinterpret_cast<void*>(0x1234));
    std::string s = format_value(obj);
    require(s.find("obj@0x") != std::string::npos, "object values get an obj@ prefix");
}
// past me was wild
// temporary btw
