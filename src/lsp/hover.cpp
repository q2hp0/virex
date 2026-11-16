#include "lsp/hover.h"

#include "lang/lang.h"
#include "stdlib/native/native.h"

#include <string>

namespace virex {
namespace lsp {

namespace {

std::string code_line(const symbol& entry) {
    switch (entry.kind) {
    case symbol_kind::function:
    case symbol_kind::method:
        return entry.detail.empty() ? "fn " + entry.name : entry.detail;
    case symbol_kind::type:
        return entry.detail.empty() ? "type " + entry.name : entry.detail;
    case symbol_kind::interface:
        return entry.detail.empty() ? "interface " + entry.name : entry.detail;
    case symbol_kind::global:
        return "var " + entry.name;
    case symbol_kind::local:
        return "let " + entry.name;
    case symbol_kind::parameter:
        return "param " + entry.name;
    case symbol_kind::field:
        return "field " + entry.name;
    }
    return entry.name;
}

json_value markdown_hover(const std::string& code, const std::string& kind,
                          const text_range& range) {
    const std::string value = "```virex\n" + code + "\n```\n\n" + kind;
    json_value contents = json_value::make_object();
    contents.set("kind", json_value::make_string("markdown"));
    contents.set("value", json_value::make_string(value));

    json_value out = json_value::make_object();
    out.set("contents", std::move(contents));
    out.set("range", range_to_json(range));
    return out;
}

const builtin_signature* find_builtin(const std::string& name) {
    static const std::vector<builtin_signature> builtins = builtin_signatures();
    for (const builtin_signature& entry : builtins) {
        if (entry.name == name) {
            return &entry;
        }
    }
    return nullptr;
}

} // namespace

json_value hover_at(const document& doc, const symbol_index& symbols,
                    std::size_t offset) {
    std::size_t begin = 0;
    std::size_t length = 0;
    if (!doc.word_at(offset, begin, length)) {
        return json_value::make_null();
    }
    const std::string word = doc.text().substr(begin, length);
    const text_range word_range = doc.range_of(begin, length);

    const symbol* declaration = symbols.at(begin);
    if (declaration == nullptr || declaration->name != word) {
        declaration = symbols.resolve(word, begin);
    }
    if (declaration != nullptr) {
        return markdown_hover(code_line(*declaration),
                              symbol_kind_name(declaration->kind), word_range);
    }

    if (const builtin_signature* builtin = find_builtin(word)) {
        const std::string code =
            builtin->name + "(" +
            (builtin->arity == 0 ? std::string()
                                 : std::to_string(builtin->arity) + " args") +
            ")";
        return markdown_hover(code, "builtin function", word_range);
    }

    if (const native_entry* native = native_by_name(word)) {
        const std::string code =
            std::string(native->name) + "(" +
            (native->arity == 0 ? std::string()
                                : std::to_string(native->arity) + " args") +
            ")";
        return markdown_hover(code, "native function", word_range);
    }

    return json_value::make_null();
}

} // namespace lsp
} // namespace virex
