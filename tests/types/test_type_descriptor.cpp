#include "test_harness.h"

#include "types/type_descriptor.h"

#include <string>
#include <vector>

namespace {

using virex::types::category;
using virex::types::descriptor;

descriptor parse_ok(const std::string& text) {
    descriptor out;
    std::string error;
    require(virex::types::parse(text, out, error), "descriptor parses: " + text);
    require(error.empty(), "successful parse leaves no error");
    return out;
}

bool parse_fails(const std::string& text) {
    descriptor out;
    std::string error;
    return !virex::types::parse(text, out, error);
}

}

void test_type_descriptor() {
    for (const char* name : {"any", "null", "int", "real", "num", "string",
                             "list", "map", "fn"}) {
        descriptor d = parse_ok(name);
        require(!d.optional, "plain names are not optional");
        require_str(d.encode(), name, "encoding keeps its spelling");
    }

    require_str(parse_ok("float").encode(), "real", "float aliases real");
    require_str(parse_ok("function").encode(), "fn", "function aliases fn");

    descriptor integer = parse_ok("int");
    require(integer.kind == category::integer, "int category");

    descriptor real = parse_ok("real");
    require(real.kind == category::real, "real category");

    descriptor number = parse_ok("num");
    require(number.kind == category::number, "num category");

    descriptor optional = parse_ok("string?");
    require(optional.kind == category::string, "optional string keeps category");
    require(optional.optional, "question mark sets optional");
    require_str(optional.encode(), "string?", "optional round trip");

    // any already includes null, so the suffix adds nothing
    descriptor any = parse_ok("any?");
    require(any.kind == category::any, "any stays any");
    require(!any.optional, "any? normalizes");
    require_str(any.encode(), "any", "any? encodes as any");

    descriptor record = parse_ok("record:m3__Point");
    require(record.kind == category::record, "record category");
    require_str(record.name, "m3__Point", "qualified record name");
    require_str(record.display(), "Point", "display strips module prefix");
    require_str(record.encode(), "record:m3__Point", "record round trip");

    descriptor iface = parse_ok("iface:Shape|area/1,scale/2");
    require(iface.kind == category::interface, "interface category");
    require_str(iface.name, "Shape", "interface name");
    require_eq(static_cast<std::int64_t>(iface.methods.size()), 2,
               "interface method count");
    require_str(iface.methods[0].name, "area", "first method name");
    require_eq(iface.methods[0].arity, 1, "first method arity");
    require_str(iface.methods[1].name, "scale", "second method name");
    require_eq(iface.methods[1].arity, 2, "second method arity");
    require_str(iface.encode(), "iface:Shape|area/1,scale/2",
                "interface round trip");

    descriptor marker;
    require(virex::types::builtin_type("int", marker), "builtin int resolves");
    require(!virex::types::builtin_type("Point", marker),
            "a record name is not builtin");
    require(virex::types::reserved_type_name("string"),
            "string is reserved");
    require(!virex::types::reserved_type_name("Point"),
            "record names stay free");

    require_str(virex::types::record_descriptor("m1__Box"),
                "record:m1__Box", "record helper");
    std::vector<virex::types::method_requirement> methods = {{"area", 1},
                                                            {"draw", 2}};
    require_str(virex::types::interface_descriptor("Shape", methods),
                "iface:Shape|area/1,draw/2", "interface helper");
    require_str(virex::types::short_name("m12__Thing"), "Thing",
                "short name strips the prefix");
    require_str(virex::types::short_name("Thing"), "Thing",
                "short name keeps plain names");

    require(parse_fails(""), "empty descriptor fails");
    require(parse_fails("int??"), "double optional fails");
    require(parse_fails("record:"), "empty record name fails");
    require(parse_fails("record:a-b"), "bad record name fails");
    require(parse_fails("iface:"), "empty interface name fails");
    require(parse_fails("iface:Shape|area"), "missing arity fails");
    require(parse_fails("iface:Shape|area/x"), "bad arity fails");
    require(parse_fails("iface:Shape|area/1,area/2"),
            "duplicate interface method fails");
    require(parse_fails("mystery"), "unknown descriptor fails");
}
