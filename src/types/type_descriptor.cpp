#include "types/type_descriptor.h"

#include <cctype>

namespace virex {
namespace types {

namespace {

const char* category_name(category kind) {
    switch (kind) {
    case category::any:
        return "any";
    case category::null_value:
        return "null";
    case category::integer:
        return "int";
    case category::real:
        return "real";
    case category::number:
        return "num";
    case category::string:
        return "string";
    case category::list:
        return "list";
    case category::map:
        return "map";
    case category::function:
        return "fn";
    case category::record:
        return "record";
    case category::interface:
        return "interface";
    }
    return "any";
}

bool plain_name(const std::string& text) {
    if (text.empty()) {
        return false;
    }
    for (unsigned char c : text) {
        if (!std::isalnum(c) && c != '_') {
            return false;
        }
    }
    return true;
}

bool parse_arity(const std::string& text, std::uint16_t& out) {
    if (text.empty() || text.size() > 5) {
        return false;
    }
    unsigned long value = 0;
    for (char c : text) {
        if (c < '0' || c > '9') {
            return false;
        }
        value = value * 10 + static_cast<unsigned long>(c - '0');
        if (value > 65535) {
            return false;
        }
    }
    out = static_cast<std::uint16_t>(value);
    return true;
}

} // namespace

std::string descriptor::encode() const {
    std::string out;
    switch (kind) {
    case category::any:
        return "any";
    case category::null_value:
        out = "null";
        break;
    case category::integer:
        out = "int";
        break;
    case category::real:
        out = "real";
        break;
    case category::number:
        out = "num";
        break;
    case category::string:
        out = "string";
        break;
    case category::list:
        out = "list";
        break;
    case category::map:
        out = "map";
        break;
    case category::function:
        out = "fn";
        break;
    case category::record:
        out = "record:" + name;
        break;
    case category::interface:
        out = "iface:" + name;
        if (!methods.empty()) {
            out.push_back('|');
            for (std::size_t i = 0; i < methods.size(); ++i) {
                if (i != 0) {
                    out.push_back(',');
                }
                out += methods[i].name;
                out.push_back('/');
                out += std::to_string(methods[i].arity);
            }
        }
        break;
    }
    if (optional) {
        out.push_back('?');
    }
    return out;
}

std::string descriptor::display() const {
    std::string out;
    switch (kind) {
    case category::record:
        out = short_name(name);
        break;
    case category::interface:
        out = name;
        break;
    default:
        out = category_name(kind);
        break;
    }
    if (optional) {
        out.push_back('?');
    }
    return out;
}

bool parse(const std::string& text, descriptor& out, std::string& error) {
    out = descriptor{};
    error.clear();
    std::string body = text;
    if (!body.empty() && body.back() == '?') {
        out.optional = true;
        body.pop_back();
    }
    if (body.empty()) {
        error = "empty type descriptor";
        return false;
    }
    if (body == "any") {
        // nullability adds nothing to a value that may already be anything
        out = descriptor{};
        return true;
    }
    if (body == "null") {
        out.kind = category::null_value;
        return true;
    }
    if (body == "int") {
        out.kind = category::integer;
        return true;
    }
    if (body == "real" || body == "float") {
        out.kind = category::real;
        return true;
    }
    if (body == "num") {
        out.kind = category::number;
        return true;
    }
    if (body == "string") {
        out.kind = category::string;
        return true;
    }
    if (body == "list") {
        out.kind = category::list;
        return true;
    }
    if (body == "map") {
        out.kind = category::map;
        return true;
    }
    if (body == "fn" || body == "function") {
        out.kind = category::function;
        return true;
    }
    if (body == "record") {
        out.kind = category::record;
        return true;
    }

    const std::string record_prefix = "record:";
    if (body.compare(0, record_prefix.size(), record_prefix) == 0) {
        const std::string name = body.substr(record_prefix.size());
        if (!plain_name(name)) {
            error = "bad record name in type descriptor";
            return false;
        }
        out.kind = category::record;
        out.name = name;
        return true;
    }

    const std::string iface_prefix = "iface:";
    if (body.compare(0, iface_prefix.size(), iface_prefix) == 0) {
        const std::string rest = body.substr(iface_prefix.size());
        const std::size_t bar = rest.find('|');
        const std::string name = rest.substr(0, bar);
        if (!plain_name(name)) {
            error = "bad interface name in type descriptor";
            return false;
        }
        out.kind = category::interface;
        out.name = name;
        if (bar == std::string::npos) {
            return true;
        }
        std::size_t at = bar + 1;
        while (at <= rest.size()) {
            const std::size_t comma = rest.find(',', at);
            const std::string item = rest.substr(
                at, comma == std::string::npos ? std::string::npos
                                               : comma - at);
            const std::size_t slash = item.rfind('/');
            if (slash == std::string::npos) {
                error = "interface method needs an arity";
                return false;
            }
            method_requirement requirement;
            requirement.name = item.substr(0, slash);
            if (!plain_name(requirement.name) ||
                !parse_arity(item.substr(slash + 1), requirement.arity)) {
                error = "bad interface method requirement";
                return false;
            }
            for (const auto& seen : out.methods) {
                if (seen.name == requirement.name) {
                    error = "duplicate interface method requirement";
                    return false;
                }
            }
            out.methods.push_back(std::move(requirement));
            if (comma == std::string::npos) {
                break;
            }
            at = comma + 1;
        }
        return true;
    }

    error = "unknown type descriptor: " + body;
    return false;
}

bool builtin_type(const std::string& name, descriptor& out) {
    static const char* names[] = {"any",  "null", "int",  "real", "num",
                                  "string", "list", "map", "fn",   "float",
                                  "function", "record"};
    bool known = false;
    for (const char* candidate : names) {
        if (name == candidate) {
            known = true;
            break;
        }
    }
    if (!known) {
        return false;
    }
    std::string error;
    return parse(name, out, error);
}

bool reserved_type_name(const std::string& name) {
    descriptor ignored;
    return builtin_type(name, ignored);
}

std::string record_descriptor(const std::string& qualified_name) {
    return "record:" + qualified_name;
}

std::string interface_descriptor(
    const std::string& display_name,
    const std::vector<method_requirement>& methods) {
    descriptor d;
    d.kind = category::interface;
    d.name = display_name;
    d.methods = methods;
    return d.encode();
}

std::string short_name(const std::string& qualified_name) {
    // modules mangle a type as m<id>__Name. the prefix is an implementation
    // detail, so diagnostics and formatting keep the source level name.
    if (qualified_name.size() > 3 && qualified_name[0] == 'm') {
        const std::size_t at = qualified_name.find("__");
        if (at != std::string::npos && at > 1) {
            bool digits = true;
            for (std::size_t i = 1; i < at; ++i) {
                if (!std::isdigit(static_cast<unsigned char>(
                        qualified_name[i]))) {
                    digits = false;
                    break;
                }
            }
            if (digits) {
                return qualified_name.substr(at + 2);
            }
        }
    }
    return qualified_name;
}

} // namespace types
} // namespace virex
