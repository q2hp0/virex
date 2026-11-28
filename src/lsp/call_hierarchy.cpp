#include "lsp/call_hierarchy.h"

#include "lsp/references.h"
#include "lsp/symbols.h"

#include <algorithm>
#include <map>
#include <tuple>
#include <utility>

namespace virex {
namespace lsp {

namespace {

constexpr std::size_t relation_limit = 5000;

// walks from a declaration name to the closing brace of its body, skipping
// comments and strings so braces inside prose never end the range early.
std::pair<std::size_t, std::size_t> body_range(const std::string& text,
                                               std::size_t begin) {
    auto skip_noise = [&](std::size_t& at) {
        if (at + 1 < text.size() && text[at] == '/' &&
            text[at + 1] == '/') {
            while (at < text.size() && text[at] != '\n') {
                ++at;
            }
            return true;
        }
        if (text[at] == '#') {
            while (at < text.size() && text[at] != '\n') {
                ++at;
            }
            return true;
        }
        if (text[at] == '"') {
            ++at;
            while (at < text.size()) {
                if (text[at] == '\\' && at + 1 < text.size()) {
                    at += 2;
                    continue;
                }
                if (text[at] == '"') {
                    ++at;
                    break;
                }
                ++at;
            }
            return true;
        }
        return false;
    };

    std::size_t at = begin;
    while (at < text.size()) {
        if (skip_noise(at)) {
            continue;
        }
        if (text[at] == '{') {
            break;
        }
        ++at;
    }
    if (at >= text.size()) {
        return {begin, text.size()};
    }
    int depth = 0;
    for (; at < text.size();) {
        if (skip_noise(at)) {
            continue;
        }
        if (text[at] == '{') {
            ++depth;
        } else if (text[at] == '}') {
            --depth;
            if (depth == 0) {
                return {begin, at + 1};
            }
        }
        ++at;
    }
    return {begin, text.size()};
}

bool callable(symbol_kind kind) {
    return kind == symbol_kind::function || kind == symbol_kind::method;
}

const symbol* callable_at(const symbol_index& symbols, const std::string& name) {
    for (const symbol& entry : symbols.all) {
        if (callable(entry.kind) && entry.name == name) {
            return &entry;
        }
    }
    return nullptr;
}

call_item make_item(const document& doc, const symbol& entry) {
    call_item out;
    out.name = entry.name;
    out.detail = entry.detail;
    out.uri = doc.uri();
    out.kind = lsp_symbol_kind(entry.kind);
    std::tie(out.start, out.end) = body_range(doc.text(), entry.offset);
    out.range = doc.range_of(out.start, out.end - out.start);
    out.selection = doc.range_of(entry.offset, entry.length);
    return out;
}

const symbol* enclosing_callable(const document& doc,
                                 const symbol_index& symbols,
                                 std::size_t offset) {
    const symbol* best = nullptr;
    std::size_t best_start = 0;
    std::size_t best_end = 0;
    for (const symbol& entry : symbols.all) {
        if (!callable(entry.kind)) {
            continue;
        }
        const std::size_t start = body_range(doc.text(), entry.offset).first;
        const std::size_t end = body_range(doc.text(), entry.offset).second;
        if (offset < start || offset >= end) {
            continue;
        }
        if (best == nullptr || start > best_start ||
            (start == best_start && end < best_end)) {
            best = &entry;
            best_start = start;
            best_end = end;
        }
    }
    return best;
}

const symbol_document* find_open(
    const std::string& uri, const std::vector<symbol_document>& documents) {
    for (const symbol_document& current : documents) {
        if (current.doc != nullptr && current.doc->uri() == uri) {
            return &current;
        }
    }
    return nullptr;
}

bool string_member(const json_value& value, const char* key, std::string& out) {
    const json_value* found = value.find(key);
    if (found == nullptr || !found->is_string()) {
        return false;
    }
    out = found->as_string();
    return true;
}

json_value item_to_json(const call_item& item,
                        const std::vector<text_range>* from) {
    json_value out = json_value::make_object();
    out.set("name", json_value::make_string(item.name));
    out.set("kind", json_value::make_number(static_cast<double>(item.kind)));
    out.set("uri", json_value::make_string(item.uri));
    out.set("range", range_to_json(item.range));
    out.set("selectionRange", range_to_json(item.selection));
    if (!item.detail.empty()) {
        out.set("detail", json_value::make_string(item.detail));
    }
    if (from != nullptr) {
        json_value ranges = json_value::make_array();
        for (const text_range& range : *from) {
            ranges.push(range_to_json(range));
        }
        out.set("fromRanges", std::move(ranges));
    }
    return out;
}

} // namespace

json_value prepare_call_hierarchy(const symbol_document& current,
                                  std::size_t offset) {
    if (current.doc == nullptr || current.symbols == nullptr) {
        return json_value::make_null();
    }
    std::size_t begin = 0;
    std::size_t length = 0;
    if (!current.doc->word_at(offset, begin, length)) {
        return json_value::make_null();
    }
    const std::string name = current.doc->text().substr(begin, length);
    const symbol* entry = callable_at(*current.symbols, name);
    if (entry == nullptr) {
        return json_value::make_null();
    }
    return item_to_json(make_item(*current.doc, *entry), nullptr);
}

bool call_item_from_json(const json_value& value,
                         const std::vector<symbol_document>& documents,
                         call_item& out) {
    if (!value.is_object() || !string_member(value, "name", out.name) ||
        !string_member(value, "uri", out.uri)) {
        return false;
    }
    const symbol_document* open = find_open(out.uri, documents);
    if (open == nullptr) {
        return false;
    }
    const json_value* range = value.find("range");
    const json_value* range_start = range == nullptr ? nullptr : range->find("start");
    const json_value* range_end = range == nullptr ? nullptr : range->find("end");
    text_position start;
    text_position end;
    if (range != nullptr && range->is_object() && range_start != nullptr &&
        range_end != nullptr && position_from_json(*range_start, start) &&
        position_from_json(*range_end, end)) {
        open->doc->offset_at(start, out.start);
        open->doc->offset_at(end, out.end);
        out.range = text_range{start, end};
    } else {
        const symbol* entry = callable_at(*open->symbols, out.name);
        if (entry == nullptr) {
            return false;
        }
        const call_item found = make_item(*open->doc, *entry);
        out = found;
        return true;
    }
    const symbol* entry = callable_at(*open->symbols, out.name);
    if (entry == nullptr) {
        return false;
    }
    const call_item found = make_item(*open->doc, *entry);
    out.detail = found.detail;
    out.selection = found.selection;
    out.kind = found.kind;
    return true;
}

std::vector<call_relation> incoming_call_relations(
    const call_item& item, const std::vector<symbol_document>& documents) {
    std::map<std::string, call_relation> grouped;
    std::size_t emitted = 0;
    for (const symbol_document& current : documents) {
        if (current.doc == nullptr || current.symbols == nullptr) {
            continue;
        }
        for (const identifier_occurrence& occurrence :
             identifier_occurrences(current.doc->text(), item.name)) {
            const symbol* caller = enclosing_callable(
                *current.doc, *current.symbols, occurrence.offset);
            if (caller == nullptr) {
                continue;
            }
            const bool in_target = current.doc->uri() == item.uri &&
                                   occurrence.offset >= item.start &&
                                   occurrence.offset < item.end;
            if (in_target && caller->name == item.name &&
                occurrence.offset == caller->offset) {
                continue; // the declaration itself is not a call
            }
            if (in_target && caller->name == item.name) {
                continue; // self calls do not show up as incoming edges
            }
            const std::string key = current.doc->uri() + "\0" + caller->name;
            auto found = grouped.find(key);
            if (found == grouped.end()) {
                call_relation relation;
                relation.item = make_item(*current.doc, *caller);
                found = grouped.emplace(key, std::move(relation)).first;
            }
            if (emitted++ < relation_limit) {
                found->second.from.push_back(current.doc->range_of(
                    occurrence.offset, occurrence.length));
            }
        }
    }

    std::vector<call_relation> out;
    out.reserve(grouped.size());
    for (auto& entry : grouped) {
        out.push_back(std::move(entry.second));
    }
    return out;
}

std::vector<call_relation> outgoing_call_relations(
    const call_item& item, const std::vector<symbol_document>& documents) {
    const symbol_document* open = find_open(item.uri, documents);
    if (open == nullptr) {
        return {};
    }
    std::size_t start = item.start;
    std::size_t end = item.end;
    if (end <= start || end > open->doc->text().size()) {
        start = 0;
        end = open->doc->text().size();
    }

    std::map<std::string, call_relation> grouped;
    std::size_t emitted = 0;
    for (const symbol& entry : open->symbols->all) {
        if (!callable(entry.kind)) {
            continue;
        }
        for (const identifier_occurrence& occurrence :
             identifier_occurrences(open->doc->text(), entry.name)) {
            if (occurrence.offset < start || occurrence.offset >= end ||
                occurrence.offset == entry.offset) {
                continue;
            }
            if (entry.name == item.name && occurrence.offset >= item.start &&
                occurrence.offset < item.end) {
                continue; // skip references inside the target's own body
            }
            auto found = grouped.find(entry.name);
            if (found == grouped.end()) {
                call_relation relation;
                relation.item = make_item(*open->doc, entry);
                found = grouped.emplace(entry.name, std::move(relation)).first;
            }
            if (emitted++ < relation_limit) {
                found->second.from.push_back(open->doc->range_of(
                    occurrence.offset, occurrence.length));
            }
        }
    }

    std::vector<call_relation> out;
    out.reserve(grouped.size());
    for (auto& entry : grouped) {
        out.push_back(std::move(entry.second));
    }
    return out;
}

json_value call_items_to_json(const std::vector<call_relation>& relations) {
    json_value out = json_value::make_array();
    for (const call_relation& relation : relations) {
        out.push(item_to_json(relation.item, &relation.from));
    }
    return out;
}

} // namespace lsp
} // namespace virex
