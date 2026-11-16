#include "types/type_checker.h"

#include "bytecode/program.h"
#include "gc/heap/heap.h"
#include "gc/objects/object.h"
#include "types/type_descriptor.h"

#include <cstdint>
#include <limits>

namespace virex {
namespace types {

namespace {

std::string failure(const descriptor& expected, const std::string& actual) {
    return "expected " + expected.display() + ", got " + actual;
}

bool has_method(const program& p, const struct_info& info,
                const method_requirement& requirement) {
    std::uint16_t member = std::numeric_limits<std::uint16_t>::max();
    for (std::size_t i = 0; i < p.members.size(); ++i) {
        if (p.members[i] == requirement.name) {
            member = static_cast<std::uint16_t>(i);
            break;
        }
    }
    if (member == std::numeric_limits<std::uint16_t>::max() ||
        member >= info.method_index.size()) {
        return false;
    }
    const std::uint16_t fn = info.method_index[member];
    if (fn == std::numeric_limits<std::uint16_t>::max() ||
        fn >= p.functions.size()) {
        return false;
    }
    return p.functions[fn].arity == requirement.arity;
}

} // namespace

std::string value_type_name(value v, heap& h) {
    if (is_null(v)) {
        return "null";
    }
    if (is_int(v)) {
        return "int";
    }
    object_header* o = h.object_of(v);
    if (o == nullptr) {
        return "value";
    }
    switch (o->kind) {
    case obj_kind::string:
        return "string";
    case obj_kind::list:
        return "list";
    case obj_kind::map:
        return "map";
    case obj_kind::real:
        return "real";
    case obj_kind::record:
        return "record";
    case obj_kind::closure:
        return "function";
    case obj_kind::cell:
        return "cell";
    }
    return "value";
}

check_result check_value(value v, const std::string& encoded,
                         const program& p, heap& h) {
    descriptor expected;
    std::string error;
    if (!parse(encoded, expected, error)) {
        return {false, "invalid type descriptor: " + error};
    }

    if (expected.kind == category::any) {
        return {};
    }
    if (is_null(v)) {
        if (expected.optional || expected.kind == category::null_value) {
            return {};
        }
        return {false, failure(expected, "null")};
    }

    object_header* o = h.object_of(v);
    const obj_kind shape = o == nullptr ? obj_kind::cell : o->kind;
    auto reject = [&]() { return check_result{false, failure(expected, value_type_name(v, h))}; };

    switch (expected.kind) {
    case category::any:
        return {};
    case category::null_value:
        return reject();
    case category::integer:
        return is_int(v) ? check_result{} : reject();
    case category::real:
    case category::number:
        if (is_int(v) || shape == obj_kind::real) {
            return {};
        }
        return reject();
    case category::string:
        return shape == obj_kind::string ? check_result{} : reject();
    case category::list:
        return shape == obj_kind::list ? check_result{} : reject();
    case category::map:
        return shape == obj_kind::map ? check_result{} : reject();
    case category::function:
        return shape == obj_kind::closure ? check_result{} : reject();
    case category::record:
        if (shape != obj_kind::record) {
            return reject();
        }
        if (expected.name.empty()) {
            return {};
        }
        if (o->type_id >= p.structs.size()) {
            return {false, failure(expected, "record")};
        }
        if (p.structs[o->type_id].name != expected.name) {
            return {false, failure(expected,
                                   short_name(p.structs[o->type_id].name))};
        }
        return {};
    case category::interface: {
        if (shape != obj_kind::record) {
            return reject();
        }
        if (o->type_id >= p.structs.size()) {
            return {false, failure(expected, "record")};
        }
        const struct_info& info = p.structs[o->type_id];
        for (const method_requirement& requirement : expected.methods) {
            if (!has_method(p, info, requirement)) {
                return {false, failure(expected, short_name(info.name))};
            }
        }
        return {};
    }
    }
    return {};
}

} // namespace types
} // namespace virex
