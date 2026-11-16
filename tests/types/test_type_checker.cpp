#include "test_harness.h"

#include "bytecode/program.h"
#include "gc/heap/heap.h"
#include "gc/objects/object.h"
#include "types/type_checker.h"

#include <cstring>
#include <limits>
#include <string>

namespace {

using namespace virex;

program make_program() {
    program p;
    p.members = {"area", "scale"};
    struct_info point;
    point.name = "m0__Point";
    point.fields = {"x"};
    point.field_index = {0xffff, 0xffff};
    point.method_index = {0, 1};
    p.structs.push_back(point);

    function_info area;
    area.name = "m0__Point__area";
    area.arity = 1;
    p.functions.push_back(area);

    function_info scale;
    scale.name = "m0__Point__scale";
    scale.arity = 2;
    p.functions.push_back(scale);
    return p;
}

bool accepts(value v, const std::string& type, const program& p, heap& h) {
    return types::check_value(v, type, p, h).ok;
}

}

void test_type_checker() {
    using namespace virex;

    program p = make_program();
    heap h(1 << 20);

    value integer = make_int(7);
    value real = make_obj(h.alloc_real(2.5));
    value text = make_obj(h.alloc_string("hi", 2));
    value list = make_obj(h.alloc_list(0));
    value map = make_obj(h.alloc_map());
    value record = make_obj(h.alloc_record(0, 1));
    value closure = make_obj(h.alloc_closure(0, nullptr, 0, false));

    require(accepts(integer, "int", p, h), "int accepts int");
    require(!accepts(real, "int", p, h), "int rejects real");
    require(!accepts(null_value, "int", p, h), "int rejects null");
    require(!accepts(text, "int", p, h), "int rejects string");

    require(accepts(real, "real", p, h), "real accepts real");
    require(accepts(integer, "real", p, h), "real accepts int");
    require(accepts(integer, "num", p, h), "num accepts int");
    require(accepts(real, "num", p, h), "num accepts real");
    require(!accepts(text, "num", p, h), "num rejects string");

    require(accepts(null_value, "null", p, h), "null accepts null");
    require(!accepts(integer, "null", p, h), "null rejects int");
    require(accepts(null_value, "string?", p, h), "optional accepts null");
    require(accepts(text, "string?", p, h), "optional accepts its base");
    require(!accepts(integer, "string?", p, h),
            "optional still rejects the wrong base");

    require(accepts(text, "string", p, h), "string accepts string");
    require(accepts(list, "list", p, h), "list accepts list");
    require(accepts(map, "map", p, h), "map accepts map");
    require(accepts(closure, "fn", p, h), "fn accepts a closure");
    require(!accepts(record, "fn", p, h), "fn rejects a record");

    require(accepts(record, "record:m0__Point", p, h),
            "record check matches the qualified name");
    require(!accepts(record, "record:m0__Other", p, h),
            "record check rejects another type");
    require(!accepts(text, "record:m0__Point", p, h),
            "record check rejects a string");

    require(accepts(record, "iface:Shape|area/1", p, h),
            "interface accepts a record with the method");
    require(accepts(record, "iface:Shape|area/1,scale/2", p, h),
            "interface accepts every promised method");
    require(!accepts(record, "iface:Shape|missing/1", p, h),
            "interface rejects a missing method");
    require(!accepts(record, "iface:Shape|area/2", p, h),
            "interface rejects a wrong arity");
    require(!accepts(text, "iface:Shape|area/1", p, h),
            "interface rejects a non record");

    require(accepts(integer, "any", p, h), "any accepts int");
    require(accepts(record, "any", p, h), "any accepts record");

    require_str(types::value_type_name(integer, h), "int", "int name");
    require_str(types::value_type_name(real, h), "real", "real name");
    require_str(types::value_type_name(text, h), "string", "string name");
    require_str(types::value_type_name(record, h), "record", "record name");
    require_str(types::value_type_name(closure, h), "function",
                "closure name");
    require_str(types::value_type_name(null_value, h), "null", "null name");

    types::check_result bad = types::check_value(integer, "record:m0__Point",
                                                p, h);
    require(!bad.ok, "failed check reports failure");
    require_str(bad.message, "expected Point, got int", "failure wording");

    types::check_result broken = types::check_value(integer, "nonsense", p, h);
    require(!broken.ok, "malformed descriptor is a failure");
    require(broken.message.find("invalid type descriptor") != std::string::npos,
            "malformed descriptor explains itself");
}
