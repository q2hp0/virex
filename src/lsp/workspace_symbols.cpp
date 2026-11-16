#include "lsp/workspace_symbols.h"

#include <algorithm>
#include <cctype>

namespace virex {
namespace lsp {

namespace {

constexpr std::size_t workspace_limit = 1000;

std::string lowercase(const std::string& text) {
    std::string out = text;
    for (char& c : out) {
        c = static_cast<char>(
            std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
}

bool outlined(symbol_kind kind) {
    return kind == symbol_kind::function || kind == symbol_kind::method ||
           kind == symbol_kind::type || kind == symbol_kind::global;
}

} // namespace

json_value workspace_symbols_to_json(
    const std::vector<symbol_document>& documents, const std::string& query) {
    const std::string needle = lowercase(query);
    json_value out = json_value::make_array();
    std::size_t emitted = 0;

    for (const symbol_document& current : documents) {
        if (current.doc == nullptr || current.symbols == nullptr) {
            continue;
        }
        for (const symbol& entry : current.symbols->all) {
            if (entry.depth != 0 || !outlined(entry.kind)) {
                continue;
            }
            if (!needle.empty() &&
                lowercase(entry.name).find(needle) == std::string::npos) {
                continue;
            }
            if (emitted++ >= workspace_limit) {
                return out;
            }

            json_value item = json_value::make_object();
            item.set("name", json_value::make_string(entry.name));
            item.set("kind",
                     json_value::make_number(lsp_symbol_kind(entry.kind)));
            item.set("location",
                     location_to_json(
                         current.doc->uri(),
                         current.doc->range_of(entry.offset, entry.length)));
            item.set("containerName",
                     json_value::make_string(symbol_kind_name(entry.kind)));
            out.push(std::move(item));
        }
    }
    return out;
}

} // namespace lsp
} // namespace virex
