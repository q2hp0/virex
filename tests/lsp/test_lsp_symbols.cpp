#include "test_harness.h"

#include "lsp/symbols.h"

#include <string>

namespace {

const virex::lsp::symbol* find_symbol(const virex::lsp::symbol_index& index,
                                      const std::string& name,
                                      virex::lsp::symbol_kind kind) {
    for (const virex::lsp::symbol& entry : index.all) {
        if (entry.name == name && entry.kind == kind) {
            return &entry;
        }
    }
    return nullptr;
}

} // namespace

void test_lsp_symbols() {
    using namespace virex::lsp;

    const std::string source =
        "var total = 0;\n"
        "type Point {\n"
        "    x,\n"
        "    y,\n"
        "}\n"
        "interface Shape {\n"
        "    fn area(self): real;\n"
        "    fn scale(self, by: num): Shape;\n"
        "}\n"
        "fn Point.sum(self) {\n"
        "    let local = self.x + self.y;\n"
        "    return local;\n"
        "}\n"
        "fn helper(n) {\n"
        "    let value = n + total;\n"
        "    try { return value; } catch (e) { return 0; }\n"
        "}\n";

    const symbol_index index = scan_symbols(source);
    require(find_symbol(index, "total", symbol_kind::global) != nullptr,
            "global var is found");
    require(find_symbol(index, "Point", symbol_kind::type) != nullptr,
            "type is found");
    require(find_symbol(index, "x", symbol_kind::field) != nullptr,
            "field x is found");
    require(find_symbol(index, "y", symbol_kind::field) != nullptr,
            "field y is found");
    require(find_symbol(index, "sum", symbol_kind::method) != nullptr,
            "method is found");
    require(find_symbol(index, "self", symbol_kind::parameter) != nullptr,
            "method receiver is a parameter");
    require(find_symbol(index, "helper", symbol_kind::function) != nullptr,
            "function is found");
    require(find_symbol(index, "n", symbol_kind::parameter) != nullptr,
            "function parameter is found");
    require(find_symbol(index, "local", symbol_kind::local) != nullptr,
            "local is found");
    require(find_symbol(index, "value", symbol_kind::local) != nullptr,
            "second local is found");
    require(find_symbol(index, "e", symbol_kind::parameter) != nullptr,
            "catch binding is a parameter");

    const symbol* shape = find_symbol(index, "Shape", symbol_kind::interface);
    require(shape != nullptr, "interface is found");
    require(shape->detail.find("interface Shape") == 0,
            "interface detail names the declaration");
    require(find_symbol(index, "area", symbol_kind::method) != nullptr,
            "interface method is found");
    require(find_symbol(index, "scale", symbol_kind::method) != nullptr,
            "second interface method is found");
    require(find_symbol(index, "by", symbol_kind::parameter) != nullptr,
            "interface method parameter is found");

    const symbol* method = find_symbol(index, "sum", symbol_kind::method);
    require(method->detail.find("fn Point.sum(self)") == 0,
            "method detail keeps the owner");

    const std::size_t value_use = source.rfind("value");
    const symbol* resolved = index.resolve("value", value_use);
    require(resolved != nullptr, "value resolves");
    require(resolved->kind == symbol_kind::local, "local wins over nothing");

    const symbol* global = index.resolve("total", source.find("value = n"));
    require(global != nullptr && global->kind == symbol_kind::global,
            "global resolves from inside a function");

    const symbol* callable = index.resolve("helper", 0);
    require(callable != nullptr && callable->kind == symbol_kind::function,
            "a function resolves before its definition");

    const std::size_t helper_offset = source.find("helper");
    const symbol* at = index.at(helper_offset);
    require(at != nullptr && at->name == "helper", "offset lookup finds a name");

    require_eq(static_cast<std::int64_t>(index.at(source.size() + 10) == nullptr),
               1, "offset past the buffer is not a symbol");

    const std::size_t occurrences =
        identifier_occurrences(source, "value").size();
    require_eq(static_cast<std::int64_t>(occurrences), 2,
               "identifier occurrences count code only");

    const std::string commented =
        "# value\n"
        "let value = \"value\";\n"
        "value;\n";
    require_eq(static_cast<std::int64_t>(
                   identifier_occurrences(commented, "value").size()),
               2, "comments and strings do not count as references");

    require_eq(static_cast<std::int64_t>(lsp_symbol_kind(symbol_kind::type)),
               23, "type kind maps to struct");
    require_eq(
        static_cast<std::int64_t>(lsp_symbol_kind(symbol_kind::function)), 12,
        "function kind maps to function");
    require_eq(
        static_cast<std::int64_t>(lsp_symbol_kind(symbol_kind::parameter)), 13,
        "parameter kind maps to variable");
    require_eq(
        static_cast<std::int64_t>(lsp_symbol_kind(symbol_kind::interface)), 11,
        "interface kind maps to interface");
}
