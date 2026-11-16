#include "lsp/document_symbols.h"

namespace virex {
namespace lsp {

namespace {

bool outlined(symbol_kind kind) {
    return kind == symbol_kind::function || kind == symbol_kind::method ||
           kind == symbol_kind::type || kind == symbol_kind::global;
}

} // namespace

json_value document_symbols_to_json(const document& doc,
                                    const symbol_index& symbols) {
    json_value out = json_value::make_array();
    for (const symbol& entry : symbols.all) {
        if (entry.depth != 0 || !outlined(entry.kind)) {
            continue;
        }
        const text_range range = doc.range_of(entry.offset, entry.length);
        json_value item = json_value::make_object();
        item.set("name", json_value::make_string(entry.name));
        item.set("detail", json_value::make_string(entry.detail));
        item.set("kind",
                 json_value::make_number(lsp_symbol_kind(entry.kind)));
        item.set("range", range_to_json(range));
        item.set("selectionRange", range_to_json(range));
        item.set("children", json_value::make_array());
        out.push(std::move(item));
    }
    return out;
}

} // namespace lsp
} // namespace virex
