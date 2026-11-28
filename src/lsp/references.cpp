#include "lsp/references.h"

#include <set>
#include <string>
#include <vector>

namespace virex {
namespace lsp {

namespace {

constexpr std::size_t reference_limit = 5000;

constexpr std::size_t cross_reference_limit = 5000;

bool word_at(const document& doc, std::size_t offset, std::string& name,
             std::size_t& begin) {
    std::size_t length = 0;
    if (!doc.word_at(offset, begin, length)) {
        return false;
    }
    name = doc.text().substr(begin, length);
    return true;
}

bool local_symbol(const symbol& entry) {
    return entry.depth != 0 || entry.kind == symbol_kind::local ||
           entry.kind == symbol_kind::parameter ||
           entry.kind == symbol_kind::field;
}

bool outlined(symbol_kind kind) {
    return kind == symbol_kind::function || kind == symbol_kind::method ||
           kind == symbol_kind::type || kind == symbol_kind::interface ||
           kind == symbol_kind::global;
}

std::string location_key(const std::string& uri, std::size_t offset) {
    return uri + "\0" + std::to_string(offset);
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

json_value references_in_documents(
    const std::vector<symbol_document>& documents,
    const symbol_document& current, std::size_t offset,
    bool include_declaration) {
    json_value out = json_value::make_array();
    if (current.doc == nullptr || current.symbols == nullptr) {
        return out;
    }
    std::string name;
    std::size_t begin = 0;
    if (!word_at(*current.doc, offset, name, begin)) {
        return out;
    }

    const symbol* at_cursor = current.symbols->at(begin);
    if (at_cursor == nullptr || at_cursor->name != name) {
        at_cursor = current.symbols->resolve(name, begin);
    }
    const bool local_only = at_cursor != nullptr && local_symbol(*at_cursor);

    std::set<std::string> excluded;
    if (!include_declaration) {
        if (local_only) {
            excluded.insert(location_key(current.doc->uri(),
                                         at_cursor->offset));
        } else {
            for (const symbol_document& scan : documents) {
                if (scan.doc == nullptr || scan.symbols == nullptr) {
                    continue;
                }
                for (const symbol& entry : scan.symbols->all) {
                    if (entry.depth == 0 && outlined(entry.kind) &&
                        entry.name == name) {
                        excluded.insert(
                            location_key(scan.doc->uri(), entry.offset));
                    }
                }
            }
        }
    }

    std::size_t emitted = 0;
    for (const symbol_document& scan : documents) {
        if (scan.doc == nullptr || scan.symbols == nullptr) {
            continue;
        }
        if (local_only && scan.doc != current.doc) {
            continue;
        }
        for (const identifier_occurrence& occurrence :
             identifier_occurrences(scan.doc->text(), name)) {
            if (excluded.count(
                    location_key(scan.doc->uri(), occurrence.offset)) != 0) {
                continue;
            }
            if (emitted++ >= cross_reference_limit) {
                return out;
            }
            out.push(location_to_json(
                scan.doc->uri(),
                scan.doc->range_of(occurrence.offset, occurrence.length)));
        }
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
