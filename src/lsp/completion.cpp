#include "lsp/completion.h"

#include "lang/lang.h"
#include "stdlib/native/native.h"

#include <algorithm>
#include <cctype>
#include <unordered_map>

namespace virex {
namespace lsp {

namespace {

constexpr std::size_t completion_limit = 512;

bool word_byte(unsigned char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c == '_';
}

std::string lowercase(const std::string& text) {
    std::string out = text;
    for (char& c : out) {
        c = static_cast<char>(
            std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
}

bool starts_with(const std::string& text, const std::string& prefix) {
    if (prefix.size() > text.size()) {
        return false;
    }
    return lowercase(text.substr(0, prefix.size())) == lowercase(prefix);
}

int completion_kind(symbol_kind kind) {
    switch (kind) {
    case symbol_kind::function:
    case symbol_kind::method:
        return 3;
    case symbol_kind::type:
        return 22;
    case symbol_kind::interface:
        return 11;
    case symbol_kind::field:
        return 5;
    case symbol_kind::global:
    case symbol_kind::local:
    case symbol_kind::parameter:
        return 6;
    }
    return 6;
}

// lower is better when two sources produce the same label.
int source_priority(symbol_kind kind) {
    switch (kind) {
    case symbol_kind::parameter:
    case symbol_kind::local:
        return 0;
    case symbol_kind::global:
        return 1;
    case symbol_kind::field:
        return 2;
    case symbol_kind::function:
    case symbol_kind::method:
        return 3;
    case symbol_kind::type:
        return 4;
    case symbol_kind::interface:
        return 4;
    }
    return 5;
}

struct collector {
    std::vector<completion_item> items;
    std::unordered_map<std::string, std::size_t> seen;
    std::unordered_map<std::string, int> priority;

    void maybe_add(completion_item item, int rank) {
        auto found = seen.find(item.label);
        if (found == seen.end()) {
            seen.emplace(item.label, items.size());
            priority.emplace(item.label, rank);
            items.push_back(std::move(item));
            return;
        }
        if (rank < priority[item.label]) {
            priority[item.label] = rank;
            items[found->second] = std::move(item);
        }
    }
};

} // namespace

std::vector<completion_item> build_completions(const document& doc,
                                               const symbol_index& symbols,
                                               std::size_t offset) {
    std::size_t begin = std::min(offset, doc.text().size());
    while (begin > 0 && word_byte(static_cast<unsigned char>(
                            doc.text()[begin - 1]))) {
        --begin;
    }
    const std::string prefix = doc.text().substr(begin, offset - begin);

    collector out;

    for (const symbol& entry : symbols.all) {
        if (!starts_with(entry.name, prefix)) {
            continue;
        }
        completion_item item;
        item.label = entry.name;
        item.kind = completion_kind(entry.kind);
        item.detail = entry.detail.empty()
                          ? std::string(symbol_kind_name(entry.kind))
                          : entry.detail;
        item.insert_text = entry.name;
        out.maybe_add(std::move(item), source_priority(entry.kind));
    }

    // keywords come after declarations so a local named "match" keeps its own
    // completion kind instead of looking like a keyword
    static const char* keywords[] = {
        "break", "case", "catch", "continue", "default", "defer", "do", "else",
        "extern", "false", "fn", "for", "if", "implements", "import", "in",
        "interface", "let", "match", "null", "return", "throw", "true",
        "try", "type", "var", "while",
    };
    for (const char* keyword : keywords) {
        if (!starts_with(keyword, prefix)) {
            continue;
        }
        completion_item item;
        item.label = keyword;
        item.kind = 14;
        item.detail = "keyword";
        item.insert_text = keyword;
        out.maybe_add(std::move(item), 8);
    }

    for (const builtin_signature& builtin : builtin_signatures()) {
        if (!starts_with(builtin.name, prefix)) {
            continue;
        }
        completion_item item;
        item.label = builtin.name;
        item.kind = 3;
        item.detail = "builtin function (" +
                      std::to_string(builtin.arity) + " args)";
        item.insert_text = builtin.name;
        out.maybe_add(std::move(item), 9);
    }

    const std::size_t count = native_count();
    for (std::size_t id = 0; id < count; ++id) {
        const native_entry* native = native_by_id(id);
        if (native == nullptr || !starts_with(native->name, prefix)) {
            continue;
        }
        completion_item item;
        item.label = native->name;
        item.kind = 3;
        item.detail = "native function (" + std::to_string(native->arity) +
                      " args)";
        item.insert_text = native->name;
        out.maybe_add(std::move(item), 10);
    }

    std::sort(out.items.begin(), out.items.end(),
              [](const completion_item& left, const completion_item& right) {
                  return left.label < right.label;
              });
    if (out.items.size() > completion_limit) {
        out.items.resize(completion_limit);
    }
    return out.items;
}

json_value completions_to_json(const std::vector<completion_item>& items) {
    json_value list = json_value::make_array();
    for (const completion_item& item : items) {
        json_value entry = json_value::make_object();
        entry.set("label", json_value::make_string(item.label));
        entry.set("kind", json_value::make_number(item.kind));
        entry.set("detail", json_value::make_string(item.detail));
        entry.set("insertText", json_value::make_string(item.insert_text));
        list.push(std::move(entry));
    }

    json_value out = json_value::make_object();
    out.set("isIncomplete", json_value::make_bool(false));
    out.set("items", std::move(list));
    return out;
}

} // namespace lsp
} // namespace virex
