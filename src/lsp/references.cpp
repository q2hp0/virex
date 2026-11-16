#include "lsp/references.h"

#include <string>
#include <vector>

namespace virex {
namespace lsp {

namespace {

constexpr std::size_t reference_limit = 5000;

bool word_at(const document& doc, std::size_t offset, std::string& name,
             std::size_t& begin) {
    std::size_t length = 0;
    if (!doc.word_at(offset, begin, length)) {
        return false;
    }
    name = doc.text().substr(begin, length);
    return true;
}

} // namespace

json_value references_to_json(const document& doc, const symbol_index& symbols,
                              std::size_t offset, bool include_declaration) {
    std::string name;
    std::size_t begin = 0;
    if (!word_at(doc, offset, name, begin)) {
        return json_value::make_array();
    }

    const symbol* declaration = symbols.resolve(name, begin);
    const std::size_t declaration_offset =
        declaration == nullptr ? static_cast<std::size_t>(-1)
                               : declaration->offset;

    json_value out = json_value::make_array();
    std::size_t emitted = 0;
    for (const identifier_occurrence& occurrence :
         identifier_occurrences(doc.text(), name)) {
        if (!include_declaration && occurrence.offset == declaration_offset) {
            continue;
        }
        if (emitted++ >= reference_limit) {
            break;
        }
        out.push(location_to_json(
            doc.uri(), doc.range_of(occurrence.offset, occurrence.length)));
    }
    return out;
}

json_value document_highlights_to_json(const document& doc,
                                       std::size_t offset) {
    std::string name;
    std::size_t begin = 0;
    if (!word_at(doc, offset, name, begin)) {
        return json_value::make_array();
    }

    json_value out = json_value::make_array();
    std::size_t emitted = 0;
    for (const identifier_occurrence& occurrence :
         identifier_occurrences(doc.text(), name)) {
        if (emitted++ >= reference_limit) {
            break;
        }
        json_value item = json_value::make_object();
        item.set("range",
                 range_to_json(doc.range_of(occurrence.offset,
                                            occurrence.length)));
        // one is text. writes and reads would need data flow, which a lexical
        // server cannot promise, so every occurrence gets the honest answer.
        item.set("kind", json_value::make_number(1));
        out.push(std::move(item));
    }
    return out;
}

} // namespace lsp
} // namespace virex
