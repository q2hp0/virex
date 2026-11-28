#include "lsp/type_definition.h"

#include "lsp/symbols.h"

#include <set>
#include <string>

namespace virex {
namespace lsp {

namespace {

constexpr std::size_t type_definition_limit = 100;

bool ident_char(char ch) {
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
           (ch >= '0' && ch <= '9') || ch == '_';
}

std::string read_ident(const std::string& source, std::size_t at) {
    while (at < source.size() &&
           (source[at] == ' ' || source[at] == '\t')) {
        ++at;
    }
    std::size_t begin = at;
    while (at < source.size() && ident_char(source[at])) {
        ++at;
    }
    return source.substr(begin, at - begin);
}

std::string annotated_type(const std::string& source, std::size_t from,
                           const std::string& name) {
    const std::string needle = name + ":";
    std::size_t at = source.find(needle, from);
    if (at == std::string::npos) {
        return "";
    }
    return read_ident(source, at + needle.size());
}

std::string return_type(const std::string& source, std::size_t from) {
    std::size_t close = source.find(')', from);
    if (close == std::string::npos) {
        return "";
    }
    std::size_t colon = source.find(':', close + 1);
    if (colon == std::string::npos) {
        return "";
    }
    std::size_t at = colon + 1;
    while (at < source.size() &&
           (source[at] == ' ' || source[at] == '\t' ||
            source[at] == '\n' || source[at] == '\r')) {
        ++at;
    }
    return read_ident(source, at);
}

bool type_declaration(const symbol& entry) {
    return entry.kind == symbol_kind::type ||
           entry.kind == symbol_kind::interface;
}

} // namespace

json_value type_definition_locations(
    const std::vector<symbol_document>& documents,
    const symbol_document& current, std::size_t offset) {
    json_value out = json_value::make_array();
    if (current.doc == nullptr || current.symbols == nullptr) {
        return out;
    }
    const std::string& source = current.doc->text();
    std::size_t begin = 0;
    std::size_t length = 0;
    if (!current.doc->word_at(offset, begin, length)) {
        return out;
    }
    const std::string word = source.substr(begin, length);

    std::string candidate;
    const symbol* at_cursor = current.symbols->at(begin);
    if (at_cursor != nullptr && type_declaration(*at_cursor)) {
        candidate = word;
    }
    if (candidate.empty()) {
        const std::string from_annotation = annotated_type(source, begin, word);
        if (!from_annotation.empty()) {
            candidate = from_annotation;
        }
    }
    if (candidate.empty() && at_cursor != nullptr &&
        (at_cursor->kind == symbol_kind::function ||
         at_cursor->kind == symbol_kind::method ||
         at_cursor->kind == symbol_kind::parameter ||
         at_cursor->kind == symbol_kind::field ||
         at_cursor->kind == symbol_kind::local ||
         at_cursor->kind == symbol_kind::global)) {
        candidate = return_type(source, at_cursor->offset);
    }
    if (candidate.empty()) {
        for (const symbol& entry : current.symbols->all) {
            if (type_declaration(entry) && entry.name == word) {
                candidate = word;
                break;
            }
        }
    }
    if (candidate.empty()) {
        return out;
    }

    std::set<std::string> emitted;
    std::size_t count = 0;
    for (const symbol_document& current_doc : documents) {
        if (current_doc.doc == nullptr || current_doc.symbols == nullptr) {
            continue;
        }
        for (const symbol& entry : current_doc.symbols->all) {
            if (!type_declaration(entry) || entry.name != candidate) {
                continue;
            }
            const std::string key = current_doc.doc->uri() + "\0" +
                                    std::to_string(entry.offset);
            if (!emitted.insert(key).second) {
                continue;
            }
            out.push(location_to_json(
                current_doc.doc->uri(),
                current_doc.doc->range_of(entry.offset, entry.length)));
            if (++count >= type_definition_limit) {
                return out;
            }
        }
    }
    return out;
}

} // namespace lsp
} // namespace virex
