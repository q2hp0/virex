#include "lsp/rename.h"

#include "lsp/protocol.h"

#include <unordered_set>

namespace virex {
namespace lsp {

namespace {

bool is_keyword(const std::string& name) {
    static const std::unordered_set<std::string> k = {
        "fn","type","interface","var","let","import","extern","if","else","for","while",
        "do","match","case","default","return","break","continue","try","catch",
        "throw","defer","in","implements","assert","print","true","false","null"};
    return k.count(name) != 0;
}

const symbol* target_symbol(const document& doc, const symbol_index& symbols,
                            std::size_t offset, std::string& word,
                            std::size_t& begin, std::size_t& length) {
    if (!doc.word_at(offset, begin, length)) return nullptr;
    word = doc.text().substr(begin, length);
    if (is_keyword(word)) return nullptr;
    const symbol* decl = symbols.at(begin);
    if (decl == nullptr || decl->name != word) {
        decl = symbols.resolve(word, begin);
    }
    return decl;
}

} // namespace

json_value prepare_rename(const document& doc, const symbol_index& symbols,
                          std::size_t offset) {
    std::string word;
    std::size_t begin = 0, length = 0;
    const symbol* decl = target_symbol(doc, symbols, offset, word, begin, length);
    if (decl == nullptr) return json_value::make_null();
    json_value out = json_value::make_object();
    out.set("range", range_to_json(doc.range_of(begin, length)));
    out.set("placeholder", json_value::make_string(word));
    return out;
}

json_value rename_symbol(const document& doc, const symbol_index& symbols,
                         std::size_t offset, const std::string& new_name) {
    if (new_name.empty()) return json_value::make_null();
    std::string word;
    std::size_t begin = 0, length = 0;
    const symbol* decl = target_symbol(doc, symbols, offset, word, begin, length);
    if (decl == nullptr) return json_value::make_null();

    // collect all occurrences of the same name that resolve to the same declaration
    std::vector<identifier_occurrence> occs = identifier_occurrences(doc.text(), word);
    json_value edits = json_value::make_array();
    for (const auto& occ : occs) {
        const symbol* r = symbols.at(occ.offset);
        if (r == nullptr || r->name != word) {
            r = symbols.resolve(word, occ.offset);
        }
        // accept if resolves to same declaration, or if both null and same name at top-level (best effort)
        bool same = (r == decl);
        if (!same && r != nullptr && decl != nullptr) {
            same = (r->offset == decl->offset && r->length == decl->length && r->kind == decl->kind);
        }
        if (!same) continue;
        json_value edit = json_value::make_object();
        edit.set("range", range_to_json(doc.range_of(occ.offset, occ.length)));
        edit.set("newText", json_value::make_string(new_name));
        edits.push(std::move(edit));
    }

    // if we couldn't resolve anything, fall back to renaming the declaration only
    if (edits.items().empty()) {
        json_value edit = json_value::make_object();
        edit.set("range", range_to_json(doc.range_of(decl->offset, decl->length)));
        edit.set("newText", json_value::make_string(new_name));
        edits.push(std::move(edit));
    }

    json_value changes = json_value::make_object();
    changes.set(doc.uri(), std::move(edits));
    json_value out = json_value::make_object();
    out.set("changes", std::move(changes));
    return out;
}

} // namespace lsp
} // namespace virex
