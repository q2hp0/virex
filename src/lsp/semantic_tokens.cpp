#include "lsp/semantic_tokens.h"

#include <algorithm>
#include <cctype>
#include <unordered_set>

namespace virex {
namespace lsp {

namespace {

enum token_type : int {
    tt_namespace = 0,
    tt_type = 1,
    tt_class = 2,
    tt_enum = 3,
    tt_interface = 4,
    tt_struct = 5,
    tt_type_parameter = 6,
    tt_parameter = 7,
    tt_variable = 8,
    tt_property = 9,
    tt_enum_member = 10,
    tt_function = 11,
    tt_method = 12,
    tt_macro = 13,
    tt_keyword = 14,
    tt_comment = 15,
    tt_string = 16,
    tt_number = 17,
    tt_operator = 18,
};

enum token_mod : int {
    tm_declaration = 1 << 0,
    tm_definition = 1 << 1,
    tm_readonly = 1 << 2,
};

struct raw_token {
    std::size_t line = 0;
    std::size_t start = 0;
    std::size_t length = 0;
    int type = tt_variable;
    int modifiers = 0;
};

bool is_ident_start(unsigned char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}
bool is_ident_body(unsigned char c) {
    return is_ident_start(c) || (c >= '0' && c <= '9');
}

const std::unordered_set<std::string>& keywords() {
    static const std::unordered_set<std::string> k = {
        "fn", "type", "interface", "var", "let", "import", "extern",
        "if", "else", "for", "while", "do", "match", "case", "default",
        "return", "break", "continue", "try", "catch", "throw", "defer",
        "in", "implements", "assert", "print",
    };
    return k;
}

const std::unordered_set<std::string>& builtin_types() {
    static const std::unordered_set<std::string> k = {
        "int", "float", "string", "bool", "byte", "rune", "any", "void",
    };
    return k;
}

const std::unordered_set<std::string>& constants() {
    static const std::unordered_set<std::string> k = {"true", "false", "null"};
    return k;
}

struct line_index {
    std::vector<std::size_t> starts;
    explicit line_index(const std::string& text) {
        starts.push_back(0);
        for (std::size_t i = 0; i < text.size(); ++i) {
            if (text[i] == '\n') starts.push_back(i + 1);
        }
    }
    std::pair<std::size_t, std::size_t> pos(std::size_t offset) const {
        auto it = std::upper_bound(starts.begin(), starts.end(), offset);
        std::size_t line = 0;
        if (it != starts.begin()) line = static_cast<std::size_t>((it - starts.begin()) - 1);
        return {line, offset - starts[line]};
    }
};

void push_token(std::vector<raw_token>& out, const line_index& idx,
                std::size_t offset, std::size_t length, int type, int mods) {
    if (length == 0) return;
    auto [line, col] = idx.pos(offset);
    out.push_back({line, col, length, type, mods});
}

} // namespace

json_value semantic_tokens_legend() {
    json_value legend = json_value::make_object();
    json_value token_types = json_value::make_array();
    const char* types[] = {
        "namespace", "type", "class", "enum", "interface", "struct",
        "typeParameter", "parameter", "variable", "property", "enumMember",
        "function", "method", "macro", "keyword", "comment", "string",
        "number", "operator"};
    for (const char* t : types) token_types.push(json_value::make_string(t));
    json_value mods = json_value::make_array();
    mods.push(json_value::make_string("declaration"));
    mods.push(json_value::make_string("definition"));
    mods.push(json_value::make_string("readonly"));
    legend.set("tokenTypes", std::move(token_types));
    legend.set("tokenModifiers", std::move(mods));
    return legend;
}

json_value semantic_tokens(const document& doc, const symbol_index& symbols,
                           const text_range* range) {
    const std::string& src = doc.text();
    line_index idx(src);
    std::vector<raw_token> raw;

    // symbol lookup by offset for classification
    auto classify_ident = [&](const std::string& name, std::size_t offset,
                              std::size_t length) -> std::pair<int, int> {
        const symbol* s = symbols.at(offset);
        if (s != nullptr && s->name == name) {
            int mods = tm_declaration | tm_definition;
            switch (s->kind) {
            case symbol_kind::function: return {tt_function, mods};
            case symbol_kind::method: return {tt_method, mods};
            case symbol_kind::type: return {tt_type, mods};
            case symbol_kind::interface: return {tt_interface, mods};
            case symbol_kind::parameter: return {tt_parameter, mods};
            case symbol_kind::field: return {tt_property, mods};
            case symbol_kind::global: return {tt_variable, mods};
            case symbol_kind::local: return {tt_variable, mods};
            }
        }
        const symbol* r = symbols.resolve(name, offset);
        if (r != nullptr) {
            switch (r->kind) {
            case symbol_kind::function: return {tt_function, 0};
            case symbol_kind::method: return {tt_method, 0};
            case symbol_kind::type: return {tt_type, 0};
            case symbol_kind::interface: return {tt_interface, 0};
            case symbol_kind::parameter: return {tt_parameter, 0};
            case symbol_kind::field: return {tt_property, 0};
            case symbol_kind::global: return {tt_variable, 0};
            case symbol_kind::local: return {tt_variable, 0};
            }
        }
        // heuristic: if followed by '(' treat as function
        std::size_t j = offset + length;
        while (j < src.size() && (src[j] == ' ' || src[j] == '\t')) ++j;
        if (j < src.size() && src[j] == '(') return {tt_function, 0};
        return {tt_variable, 0};
    };

    std::size_t i = 0;
    while (i < src.size()) {
        unsigned char c = static_cast<unsigned char>(src[i]);
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') { ++i; continue; }
        // comments
        if (c == '#' || (c == '/' && i + 1 < src.size() && src[i + 1] == '/')) {
            std::size_t start = i;
            while (i < src.size() && src[i] != '\n') ++i;
            push_token(raw, idx, start, i - start, tt_comment, 0);
            continue;
        }
        // strings
        if (c == '"') {
            std::size_t start = i;
            ++i;
            while (i < src.size()) {
                if (src[i] == '\\' && i + 1 < src.size()) { i += 2; continue; }
                if (src[i] == '"') { ++i; break; }
                if (src[i] == '\n') break;
                ++i;
            }
            push_token(raw, idx, start, i - start, tt_string, 0);
            continue;
        }
        // numbers
        if (std::isdigit(c)) {
            std::size_t start = i;
            if (c == '0' && i + 1 < src.size() && (src[i + 1] == 'x' || src[i + 1] == 'X')) {
                i += 2;
                while (i < src.size() && std::isxdigit(static_cast<unsigned char>(src[i]))) ++i;
            } else {
                while (i < src.size() && std::isdigit(static_cast<unsigned char>(src[i]))) ++i;
                if (i < src.size() && src[i] == '.' && i + 1 < src.size() &&
                    std::isdigit(static_cast<unsigned char>(src[i + 1]))) {
                    ++i;
                    while (i < src.size() && std::isdigit(static_cast<unsigned char>(src[i]))) ++i;
                }
                if (i < src.size() && (src[i] == 'e' || src[i] == 'E')) {
                    std::size_t save = i;
                    ++i;
                    if (i < src.size() && (src[i] == '+' || src[i] == '-')) ++i;
                    if (i < src.size() && std::isdigit(static_cast<unsigned char>(src[i]))) {
                        while (i < src.size() && std::isdigit(static_cast<unsigned char>(src[i]))) ++i;
                    } else {
                        i = save;
                    }
                }
            }
            push_token(raw, idx, start, i - start, tt_number, 0);
            continue;
        }
        // identifiers / keywords
        if (is_ident_start(c)) {
            std::size_t start = i;
            while (i < src.size() && is_ident_body(static_cast<unsigned char>(src[i]))) ++i;
            std::string word = src.substr(start, i - start);
            if (keywords().count(word)) {
                push_token(raw, idx, start, i - start, tt_keyword, 0);
            } else if (constants().count(word)) {
                push_token(raw, idx, start, i - start, tt_macro, tm_readonly);
            } else if (builtin_types().count(word)) {
                push_token(raw, idx, start, i - start, tt_type, 0);
            } else {
                auto [tt, tm] = classify_ident(word, start, i - start);
                push_token(raw, idx, start, i - start, tt, tm);
            }
            continue;
        }
        // operators / punctuation
        // multi-char operators
        const char* ops[] = {
            "<<=", ">>=", "==", "!=", "<=", ">=", "&&=", "||=", "&&", "||",
            "++", "--", "<<", ">>", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=",
            nullptr};
        bool matched = false;
        for (int k = 0; ops[k] != nullptr; ++k) {
            std::string op = ops[k];
            if (src.compare(i, op.size(), op) == 0) {
                // treat punctuation-like as operator tokens only for operator chars
                bool is_op = true;
                for (char oc : op) {
                    if (oc == '(' || oc == ')' || oc == '{' || oc == '}' || oc == '[' || oc == ']' || oc == ',' || oc == ';' || oc == '.') { is_op = false; break; }
                }
                if (is_op) push_token(raw, idx, i, op.size(), tt_operator, 0);
                i += op.size();
                matched = true;
                break;
            }
        }
        if (matched) continue;
        // single char operator
        if (std::string("+-*/%<>=!&|^~?:").find(static_cast<char>(c)) != std::string::npos) {
            push_token(raw, idx, i, 1, tt_operator, 0);
            ++i;
            continue;
        }
        ++i;
    }

    // sort by position
    std::sort(raw.begin(), raw.end(), [](const raw_token& a, const raw_token& b) {
        if (a.line != b.line) return a.line < b.line;
        return a.start < b.start;
    });

    if (range != nullptr) {
        raw.erase(std::remove_if(raw.begin(), raw.end(),
                                 [&](const raw_token& t) {
                                     if (t.line < range->start.line ||
                                         t.line > range->end.line) {
                                         return true;
                                     }
                                     if (t.line == range->start.line &&
                                         t.start + t.length <= range->start.character) {
                                         return true;
                                     }
                                     if (t.line == range->end.line &&
                                         t.start >= range->end.character) {
                                         return true;
                                     }
                                     return false;
                                 }),
                  raw.end());
    }

    json_value data = json_value::make_array();
    std::size_t prev_line = 0;
    std::size_t prev_start = 0;
    bool first = true;
    for (const raw_token& t : raw) {
        std::size_t delta_line = t.line - prev_line;
        std::size_t delta_start = (delta_line == 0) ? (t.start - prev_start) : t.start;
        data.push(json_value::make_number(static_cast<double>(delta_line)));
        data.push(json_value::make_number(static_cast<double>(delta_start)));
        data.push(json_value::make_number(static_cast<double>(t.length)));
        data.push(json_value::make_number(static_cast<double>(t.type)));
        data.push(json_value::make_number(static_cast<double>(t.modifiers)));
        prev_line = t.line;
        prev_start = t.start;
        first = false;
    }
    (void)first;

    json_value out = json_value::make_object();
    out.set("data", std::move(data));
    return out;
}

json_value semantic_tokens_full(const document& doc, const symbol_index& symbols) {
    return semantic_tokens(doc, symbols, nullptr);
}

json_value semantic_tokens_range(const document& doc, const symbol_index& symbols,
                                 const text_range& range) {
    return semantic_tokens(doc, symbols, &range);
}

} // namespace lsp
} // namespace virex
