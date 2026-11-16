#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace virex {
namespace types {

// a declared type is stored on the wire in one short text form. the compiler
// writes it next to an annotated boundary and the runtime reads the same string
// back when a value crosses that boundary, so one grammar serves both sides.
enum class category {
    any,
    null_value,
    integer,
    real,
    number,
    string,
    list,
    map,
    function,
    record,
    interface,
};

struct method_requirement {
    std::string name;
    std::uint16_t arity = 0;
};

struct descriptor {
    category kind = category::any;
    // qualified record name, or the display name of an interface
    std::string name;
    // interface methods are checked structurally when a value arrives
    std::vector<method_requirement> methods;
    bool optional = false;

    std::string encode() const;
    std::string display() const;
};

// parses the canonical encoding. a malformed descriptor is a compiler or
// artifact failure, never something a running program should have to guess at.
bool parse(const std::string& text, descriptor& out, std::string& error);

// resolves the names that belong to the language itself. returns false for a
// record or interface name, which a module has to resolve in its own scope.
bool builtin_type(const std::string& name, descriptor& out);

// true for a name a module may not reuse for a record or interface.
bool reserved_type_name(const std::string& name);

std::string record_descriptor(const std::string& qualified_name);
std::string interface_descriptor(
    const std::string& display_name,
    const std::vector<method_requirement>& methods);

// strips a module mangling prefix for an error message.
std::string short_name(const std::string& qualified_name);

} // namespace types
} // namespace virex
