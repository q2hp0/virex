#include "lsp/symbols.h"

#include <algorithm>
#include <cctype>

namespace virex {
namespace lsp {

namespace {

enum class token_kind { ident, number, string, punct };

struct scan_token {
    token_kind kind = token_kind::punct;
    std::string text;
    std::size_t offset = 0;
    std::size_t length = 0;
};

bool ident_start(unsigned char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

bool ident_body(unsigned char c) {
    return ident_start(c) || (c >= '0' && c <= '9');
}

std::vector<scan_token> tokenize(const std::string& source) {
    std::vector<scan_token> out;
    std::size_t at = 0;
    while (at < source.size()) {
        const unsigned char c = static_cast<unsigned char>(source[at]);
        if (std::isspace(c) != 0) {
            ++at;
            continue;
        }
        if (c == '#' || (c == '/' && at + 1 < source.size() &&
                         source[at + 1] == '/')) {
            while (at < source.size() && source[at] != '\n') {
                ++at;
            }
            continue;
        }
        if (c == '"') {
            const std::size_t start = at;
            ++at;
            while (at < source.size()) {
                if (source[at] == '\\' && at + 1 < source.size()) {
                    at += 2;
                    continue;
                }
                if (source[at] == '"') {
                    ++at;
                    break;
                }
                ++at;
            }
            scan_token token;
            token.kind = token_kind::string;
            token.offset = start;
            token.length = at - start;
            out.push_back(std::move(token));
            continue;
        }
        if (ident_start(c)) {
            const std::size_t start = at;
            while (at < source.size() &&
                   ident_body(static_cast<unsigned char>(source[at]))) {
                ++at;
            }
            scan_token token;
            token.kind = token_kind::ident;
            token.text = source.substr(start, at - start);
            token.offset = start;
            token.length = at - start;
            out.push_back(std::move(token));
            continue;
        }
        if (std::isdigit(c) != 0) {
            const std::size_t start = at;
            while (at < source.size()) {
                const unsigned char d = static_cast<unsigned char>(source[at]);
                if (std::isalnum(d) != 0 || d == '.' || d == '_') {
                    ++at;
                } else {
                    break;
                }
            }
            scan_token token;
            token.kind = token_kind::number;
            token.offset = start;
            token.length = at - start;
            out.push_back(std::move(token));
            continue;
        }
        scan_token token;
        token.kind = token_kind::punct;
        token.text.assign(1, source[at]);
        token.offset = at;
        token.length = 1;
        out.push_back(std::move(token));
        ++at;
    }
    return out;
}

bool is_punct(const scan_token& token, const char* text) {
    return token.kind == token_kind::punct && token.text == text;
}

bool is_ident(const scan_token& token, const char* text) {
    return token.kind == token_kind::ident && token.text == text;
}

std::string collapse(const std::string& text, std::size_t limit = 120) {
    std::string out;
    bool pending_space = false;
    for (char c : text) {
        if (std::isspace(static_cast<unsigned char>(c)) != 0) {
            pending_space = !out.empty();
            continue;
        }
        if (pending_space) {
            out.push_back(' ');
            pending_space = false;
        }
        out.push_back(c);
        if (out.size() >= limit) {
            out += "...";
            break;
        }
    }
    return out;
}

void add_parameter(const scan_token& token, const std::string& owner,
                   std::size_t depth, symbol_index& index) {
    symbol entry;
    entry.name = token.text;
    entry.kind = symbol_kind::parameter;
    entry.offset = token.offset;
    entry.length = token.length;
    entry.depth = depth;
    entry.detail = "parameter of " + owner;
    index.add(std::move(entry));
}

// parameters start after the opening parenthesis and are separated by commas
// at the parameter list level. a default value may contain calls, so nested
// parentheses are skipped instead of being treated as separators.
void collect_parameters(const std::vector<scan_token>& tokens,
                        std::size_t open, const std::string& owner,
                        std::size_t depth, symbol_index& index) {
    if (open >= tokens.size() || !is_punct(tokens[open], "(")) {
        return;
    }
    int nesting = 0;
    bool want_name = true;
    for (std::size_t i = open + 1; i < tokens.size(); ++i) {
        const scan_token& token = tokens[i];
        if (is_punct(token, "(") || is_punct(token, "[") ||
            is_punct(token, "{")) {
            ++nesting;
            continue;
        }
        if (is_punct(token, ")") || is_punct(token, "]") ||
            is_punct(token, "}")) {
            if (nesting == 0) {
                break;
            }
            --nesting;
            continue;
        }
        if (nesting != 0) {
            continue;
        }
        if (is_punct(token, ",")) {
            want_name = true;
            continue;
        }
        if (want_name && token.kind == token_kind::ident &&
            !is_ident(token, "fn")) {
            add_parameter(token, owner, depth, index);
            want_name = false;
        }
    }
}

// type fields are the identifiers directly inside the declaration braces.
// only the first name in each comma separated slot is a field, so a default
// value or a nested expression cannot add a false field.
void collect_fields(const std::vector<scan_token>& tokens,
                    std::size_t after_name, const std::string& type_name,
                    symbol_index& index) {
    std::size_t open = after_name;
    while (open < tokens.size() && !is_punct(tokens[open], "{")) {
        if (is_punct(tokens[open], ";") || is_punct(tokens[open], "}")) {
            return;
        }
        ++open;
    }
    if (open >= tokens.size()) {
        return;
    }
    int nesting = 0;
    bool want_name = true;
    for (std::size_t i = open + 1; i < tokens.size(); ++i) {
        const scan_token& token = tokens[i];
        if (is_punct(token, "{")) {
            ++nesting;
            continue;
        }
        if (is_punct(token, "}")) {
            if (nesting == 0) {
                break;
            }
            --nesting;
            continue;
        }
        if (nesting != 0) {
            continue;
        }
        if (is_punct(token, ",")) {
            want_name = true;
            continue;
        }
        if (want_name && token.kind == token_kind::ident) {
            symbol entry;
            entry.name = token.text;
            entry.kind = symbol_kind::field;
            entry.offset = token.offset;
            entry.length = token.length;
            entry.depth = 1;
            entry.detail = "field of " + type_name;
            index.add(std::move(entry));
            want_name = false;
        }
    }
}

std::size_t declaration_end(const std::vector<scan_token>& tokens,
                            std::size_t begin) {
    int parentheses = 0;
    for (std::size_t i = begin; i < tokens.size(); ++i) {
        const scan_token& token = tokens[i];
        if (is_punct(token, "(")) {
            ++parentheses;
        } else if (is_punct(token, ")")) {
            if (parentheses > 0) {
                --parentheses;
            }
        } else if (parentheses == 0 &&
                   (is_punct(token, "{") || is_punct(token, ";"))) {
            return token.offset;
        }
    }
    return tokens.empty() ? 0 : tokens.back().offset + tokens.back().length;
}

} // namespace

void symbol_index::add(symbol entry) {
    all.push_back(std::move(entry));
}

void symbol_index::sort_by_offset() {
    std::stable_sort(all.begin(), all.end(),
                     [](const symbol& left, const symbol& right) {
                         return left.offset < right.offset;
                     });
}

const symbol* symbol_index::at(std::size_t offset) const {
    for (const symbol& entry : all) {
        if (offset >= entry.offset && offset < entry.offset + entry.length) {
            return &entry;
        }
    }
    return nullptr;
}

const symbol* symbol_index::resolve(const std::string& name,
                                    std::size_t offset) const {
    const symbol* nearest_variable = nullptr;
    const symbol* first_callable = nullptr;
    const symbol* first_any = nullptr;

    for (const symbol& entry : all) {
        if (entry.name != name) {
            continue;
        }
        if (first_any == nullptr) {
            first_any = &entry;
        }
        const bool variable = entry.kind == symbol_kind::local ||
                              entry.kind == symbol_kind::parameter ||
                              entry.kind == symbol_kind::global;
        if (variable && entry.offset <= offset &&
            (nearest_variable == nullptr ||
             entry.offset > nearest_variable->offset)) {
            nearest_variable = &entry;
        }
        const bool callable = entry.kind == symbol_kind::function ||
                              entry.kind == symbol_kind::method ||
                              entry.kind == symbol_kind::type;
        if (callable && first_callable == nullptr) {
            first_callable = &entry;
        }
    }
    if (nearest_variable != nullptr) {
        return nearest_variable;
    }
    if (first_callable != nullptr) {
        return first_callable;
    }
    return first_any;
}

symbol_index scan_symbols(const std::string& source) {
    symbol_index index;
    const std::vector<scan_token> tokens = tokenize(source);
    std::size_t depth = 0;

    for (std::size_t i = 0; i < tokens.size(); ++i) {
        const scan_token& token = tokens[i];
        if (is_punct(token, "{")) {
            ++depth;
            continue;
        }
        if (is_punct(token, "}")) {
            if (depth > 0) {
                --depth;
            }
            continue;
        }
        if (token.kind != token_kind::ident) {
            continue;
        }

        bool is_extern_fn = is_ident(token, "extern") && i + 2 < tokens.size() &&
                            is_ident(tokens[i + 1], "fn") &&
                            tokens[i + 2].kind == token_kind::ident;
        bool is_fn = is_ident(token, "fn") && i + 1 < tokens.size() &&
                     tokens[i + 1].kind == token_kind::ident;
        if (is_fn || is_extern_fn) {
            std::size_t keyword_index = is_extern_fn ? i + 1 : i;
            std::size_t name_index = is_extern_fn ? i + 2 : i + 1;
            std::string owner;
            bool method = false;
            if (!is_extern_fn && i + 3 < tokens.size() &&
                is_punct(tokens[i + 2], ".") &&
                tokens[i + 3].kind == token_kind::ident) {
                owner = tokens[i + 1].text;
                name_index = i + 3;
                method = true;
            }
            const scan_token& name = tokens[name_index];
            symbol entry;
            entry.name = name.text;
            entry.kind = method ? symbol_kind::method : symbol_kind::function;
            entry.offset = name.offset;
            entry.length = name.length;
            entry.depth = depth;
            entry.detail = collapse(source.substr(
                tokens[keyword_index].offset,
                declaration_end(tokens, keyword_index) - tokens[keyword_index].offset));
            index.add(std::move(entry));
            collect_parameters(tokens, name_index + 1,
                               method ? owner + "." + name.text : name.text,
                               depth, index);
            continue;
        }

        if (is_ident(token, "type") && i + 1 < tokens.size() &&
            tokens[i + 1].kind == token_kind::ident) {
            const scan_token& name = tokens[i + 1];
            symbol entry;
            entry.name = name.text;
            entry.kind = symbol_kind::type;
            entry.offset = name.offset;
            entry.length = name.length;
            entry.depth = depth;
            entry.detail = "type " + name.text;
            index.add(std::move(entry));
            collect_fields(tokens, i + 2, name.text, index);
            continue;
        }

        if (is_ident(token, "interface") && i + 1 < tokens.size() &&
            tokens[i + 1].kind == token_kind::ident) {
            const scan_token& name = tokens[i + 1];
            symbol entry;
            entry.name = name.text;
            entry.kind = symbol_kind::interface;
            entry.offset = name.offset;
            entry.length = name.length;
            entry.depth = depth;
            entry.detail = "interface " + name.text;
            index.add(std::move(entry));
            // interface methods are promises, not record methods, but they are
            // useful in completion and hover all the same
            std::size_t open = i + 2;
            while (open < tokens.size() && !is_punct(tokens[open], "{")) {
                if (is_punct(tokens[open], ";") ||
                    is_punct(tokens[open], "}")) {
                    break;
                }
                ++open;
            }
            int nesting = 0;
            for (std::size_t m = open + 1; m + 1 < tokens.size(); ++m) {
                if (is_punct(tokens[m], "{")) {
                    ++nesting;
                    continue;
                }
                if (is_punct(tokens[m], "}")) {
                    if (nesting == 0) {
                        break;
                    }
                    --nesting;
                    continue;
                }
                if (nesting != 0 || !is_ident(tokens[m], "fn") ||
                    tokens[m + 1].kind != token_kind::ident) {
                    continue;
                }
                symbol method;
                method.name = tokens[m + 1].text;
                method.kind = symbol_kind::method;
                method.offset = tokens[m + 1].offset;
                method.length = tokens[m + 1].length;
                method.depth = depth + 1;
                method.detail = "interface method " + name.text + "." +
                                tokens[m + 1].text;
                index.add(std::move(method));
                collect_parameters(tokens, m + 2,
                                   name.text + "." + tokens[m + 1].text,
                                   depth + 1, index);
            }
            continue;
        }

        if ((is_ident(token, "var") || is_ident(token, "let")) &&
            i + 1 < tokens.size() &&
            tokens[i + 1].kind == token_kind::ident) {
            const scan_token& name = tokens[i + 1];
            symbol entry;
            entry.name = name.text;
            entry.kind = depth == 0 ? symbol_kind::global : symbol_kind::local;
            entry.offset = name.offset;
            entry.length = name.length;
            entry.depth = depth;
            entry.detail = depth == 0 ? "global " + name.text
                                      : "local " + name.text;
            index.add(std::move(entry));
            continue;
        }

        if (is_ident(token, "catch") && i + 2 < tokens.size() &&
            is_punct(tokens[i + 1], "(") &&
            tokens[i + 2].kind == token_kind::ident) {
            add_parameter(tokens[i + 2], "catch", depth, index);
            continue;
        }
    }

    index.sort_by_offset();
    return index;
}

std::vector<identifier_occurrence> identifier_occurrences(
    const std::string& source, const std::string& name) {
    std::vector<identifier_occurrence> out;
    if (name.empty()) {
        return out;
    }
    for (const scan_token& token : tokenize(source)) {
        if (token.kind == token_kind::ident && token.text == name) {
            out.push_back({token.offset, token.length});
        }
    }
    return out;
}

int lsp_symbol_kind(symbol_kind kind) {
    switch (kind) {
    case symbol_kind::function:
    case symbol_kind::method:
        return 12;
    case symbol_kind::type:
        return 23;
    case symbol_kind::interface:
        return 11;
    case symbol_kind::field:
        return 8;
    case symbol_kind::global:
    case symbol_kind::local:
    case symbol_kind::parameter:
        return 13;
    }
    return 13;
}

const char* symbol_kind_name(symbol_kind kind) {
    switch (kind) {
    case symbol_kind::function:
        return "function";
    case symbol_kind::method:
        return "method";
    case symbol_kind::type:
        return "type";
    case symbol_kind::interface:
        return "interface";
    case symbol_kind::global:
        return "global";
    case symbol_kind::local:
        return "local";
    case symbol_kind::parameter:
        return "parameter";
    case symbol_kind::field:
        return "field";
    }
    return "symbol";
}

} // namespace lsp
} // namespace virex
