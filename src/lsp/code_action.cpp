#include "lsp/code_action.h"

#include <cctype>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace virex {
namespace lsp {

namespace {

enum class token_kind { ident, punct };

struct token {
    token_kind kind = token_kind::punct;
    std::string text;
    std::size_t offset = 0;
    std::size_t length = 0;
    std::size_t depth = 0;
};

bool ident_start(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

bool ident_body(char c) {
    return ident_start(c) || (c >= '0' && c <= '9');
}

bool is_operator(const std::string& text) {
    static const char* operators[] = {
        "<<=", ">>=", "\?\?=", "&&=", "||=", "==", "!=", "<=", ">=", "++",
        "--", "+=", "-=", "*=", "/=", "%=", "&&", "||", "<<", ">>", "&=",
        "|=", "^=",
    };
    for (const char* candidate : operators) {
        if (text == candidate) {
            return true;
        }
    }
    return false;
}

bool writes_binding(const token& next, const token* previous) {
    if (next.kind != token_kind::punct) {
        return false;
    }
    if (next.text == "=" || is_operator(next.text)) {
        return true;
    }
    return (next.text == "++" || next.text == "--") ||
           (previous != nullptr && previous->kind == token_kind::punct &&
            (previous->text == "++" || previous->text == "--"));
}

std::vector<token> tokenize(const std::string& src) {
    static const char* operators[] = {
        "<<=", ">>=", "\?\?=", "&&=", "||=", "==", "!=", "<=", ">=", "++",
        "--", "+=", "-=", "*=", "/=", "%=", "&&", "||", "<<", ">>", "&=",
        "|=", "^=",
    };
    std::vector<token> out;
    std::size_t depth = 0;
    std::size_t at = 0;
    while (at < src.size()) {
        const char c = src[at];
        if (std::isspace(static_cast<unsigned char>(c)) != 0) {
            ++at;
            continue;
        }
        if (c == '#' || (c == '/' && at + 1 < src.size() && src[at + 1] == '/')) {
            while (at < src.size() && src[at] != '\n') {
                ++at;
            }
            continue;
        }
        if (c == '"') {
            bool escaped = false;
            ++at;
            while (at < src.size() && src[at] != '\n') {
                if (escaped) {
                    escaped = false;
                } else if (src[at] == '\\') {
                    escaped = true;
                } else if (src[at] == '"') {
                    ++at;
                    break;
                }
                ++at;
            }
            continue;
        }
        if (ident_start(c)) {
            const std::size_t begin = at;
            while (at < src.size() && ident_body(src[at])) {
                ++at;
            }
            out.push_back({token_kind::ident, src.substr(begin, at - begin),
                           begin, at - begin, depth});
            continue;
        }

        std::string op;
        for (const char* candidate : operators) {
            const std::string text(candidate);
            if (src.compare(at, text.size(), text) == 0 &&
                text.size() > op.size()) {
                op = text;
            }
        }
        const std::size_t length = op.empty() ? 1 : op.size();
        const std::string text = op.empty() ? std::string(1, c) : op;
        out.push_back({token_kind::punct, text, at, length, depth});
        if (text == "}") {
            if (depth > 0) {
                --depth;
            }
        } else if (text == "{") {
            ++depth;
        }
        at += length;
    }
    return out;
}

void append_action(const document& doc, const token& keyword,
                   json_value& out) {
    json_value action = json_value::make_object();
    action.set("title", json_value::make_string("use let for an unchanged binding"));
    action.set("kind", json_value::make_string("refactor.rewrite"));

    json_value replacement = json_value::make_object();
    replacement.set("range",
                    range_to_json(doc.range_of(keyword.offset, keyword.length)));
    replacement.set("newText", json_value::make_string("let"));

    json_value edits = json_value::make_array();
    edits.push(std::move(replacement));
    json_value changes = json_value::make_object();
    changes.set(doc.uri(), std::move(edits));
    json_value edit = json_value::make_object();
    edit.set("changes", std::move(changes));
    action.set("edit", std::move(edit));
    out.push(std::move(action));
}

} // namespace

json_value code_actions(const document& doc, const text_range& range) {
    json_value out = json_value::make_array();
    std::size_t begin = 0;
    std::size_t end = 0;
    if (!doc.offset_at(range.start, begin) || !doc.offset_at(range.end, end)) {
        return out;
    }

    const std::vector<token> tokens = tokenize(doc.text());
    for (std::size_t i = 0; i + 1 < tokens.size(); ++i) {
        const token& keyword = tokens[i];
        if (keyword.kind != token_kind::ident || keyword.text != "var" ||
            keyword.depth == 0 || keyword.offset < begin ||
            keyword.offset >= end) {
            continue;
        }
        const token& name = tokens[i + 1];
        if (name.kind != token_kind::ident) {
            continue;
        }

        bool assigned = false;
        for (std::size_t j = i + 2; j < tokens.size(); ++j) {
            if (tokens[j].kind != token_kind::ident ||
                tokens[j].text != name.text) {
                continue;
            }
            const token* previous = j > 0 ? &tokens[j - 1] : nullptr;
            const token* next = j + 1 < tokens.size() ? &tokens[j + 1] : nullptr;
            if (next != nullptr && writes_binding(*next, previous)) {
                assigned = true;
                break;
            }
        }
        if (!assigned) {
            append_action(doc, keyword, out);
        }
    }
    return out;
}

} // namespace lsp
} // namespace virex
