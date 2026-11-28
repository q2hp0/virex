#include "lsp/definition.h"

#include <set>
#include <string>

namespace virex {
namespace lsp {

namespace {

constexpr std::size_t definition_limit = 100;

const symbol* local_declaration(const symbol_index& symbols,
                                std::size_t begin, const std::string& word) {
    const symbol* declaration = symbols.at(begin);
    if (declaration == nullptr || declaration->name != word) {
        declaration = symbols.resolve(word, begin);
    }
    if (declaration == nullptr || declaration->length == 0) {
        return nullptr;
    }
    return declaration;
}

bool outlined(symbol_kind kind) {
    return kind == symbol_kind::function || kind == symbol_kind::method ||
           kind == symbol_kind::type || kind == symbol_kind::interface ||
           kind == symbol_kind::global;
}

} // namespace

json_value definition_at(const document& doc, const symbol_index& symbols,
                         std::size_t offset) {
    std::size_t begin = 0;
    std::size_t length = 0;
    if (!doc.word_at(offset, begin, length)) {
        return json_value::make_null();
    }
    const std::string word = doc.text().substr(begin, length);
    const symbol* declaration = local_declaration(symbols, begin, word);
    if (declaration == nullptr) {
        return json_value::make_null();
    }
    return location_to_json(
        doc.uri(), doc.range_of(declaration->offset, declaration->length));
}

json_value definition_in_documents(
    const std::vector<symbol_document>& documents,
    const symbol_document& current, std::size_t offset) {
    if (current.doc == nullptr || current.symbols == nullptr) {
        return json_value::make_null();
    }
    std::size_t begin = 0;
    std::size_t length = 0;
    if (!current.doc->word_at(offset, begin, length)) {
        return json_value::make_null();
    }
    const std::string word = current.doc->text().substr(begin, length);
    const symbol* local = local_declaration(*current.symbols, begin, word);
    if (local != nullptr) {
        return location_to_json(
            current.doc->uri(),
            current.doc->range_of(local->offset, local->length));
    }

    json_value out = json_value::make_array();
    std::set<std::string> emitted;
    for (const symbol_document& scan : documents) {
        if (scan.doc == nullptr || scan.symbols == nullptr) {
            continue;
        }
        for (const symbol& entry : scan.symbols->all) {
            if (entry.depth != 0 || !outlined(entry.kind) ||
                entry.name != word) {
                continue;
            }
            const std::string key = scan.doc->uri() + "\0" +
                                    std::to_string(entry.offset);
            if (!emitted.insert(key).second) {
                continue;
            }
            out.push(location_to_json(
                scan.doc->uri(),
                scan.doc->range_of(entry.offset, entry.length)));
            if (out.items().size() >= definition_limit) {
                return out;
            }
        }
    }
    return out;
}

} // namespace lsp
} // namespace virex
