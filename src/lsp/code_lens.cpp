#include "lsp/code_lens.h"

#include <string>
#include <utility>

namespace virex {
namespace lsp {

namespace {

constexpr std::size_t lens_limit = 500;
constexpr std::size_t usage_limit = 5000;

bool lens_symbol(const symbol& entry) {
    if (entry.depth != 0) {
        return false;
    }
    return entry.kind == symbol_kind::function ||
           entry.kind == symbol_kind::method ||
           entry.kind == symbol_kind::type ||
           entry.kind == symbol_kind::interface ||
           entry.kind == symbol_kind::global;
}

std::size_t count_uses(const std::string& name,
                       const std::vector<symbol_document>& documents) {
    std::size_t total = 0;
    for (const symbol_document& scan : documents) {
        if (scan.doc == nullptr) {
            continue;
        }
        for (const identifier_occurrence& occurrence :
             identifier_occurrences(scan.doc->text(), name)) {
            (void)occurrence;
            if (++total >= usage_limit) {
                return total;
            }
        }
    }
    return total;
}

} // namespace

json_value code_lenses_to_json(
    const document& doc, const symbol_index& symbols,
    const std::vector<symbol_document>& documents) {
    json_value out = json_value::make_array();
    std::size_t emitted = 0;
    for (const symbol& entry : symbols.all) {
        if (!lens_symbol(entry)) {
            continue;
        }
        if (emitted++ >= lens_limit) {
            break;
        }
        const std::size_t uses = count_uses(entry.name, documents);
        json_value item = json_value::make_object();
        item.set("range", range_to_json(doc.range_of(entry.offset,
                                                     entry.length)));
        item.set("title", json_value::make_string(
                              std::to_string(uses) + (uses == 1 ? " use" : " uses")));
        out.push(std::move(item));
    }
    return out;
}

} // namespace lsp
} // namespace virex
