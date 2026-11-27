#include "lsp/signature_help.h"

#include "lang/lang.h"
#include "stdlib/native/native.h"

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

namespace virex {
namespace lsp {

namespace {

struct call_context {
    std::string name;
    std::size_t active_param = 0;
    bool found = false;
};

bool is_ident_char(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) || c == '_';
}

call_context find_call(const std::string& text, std::size_t offset) {
    call_context ctx;
    if (offset > text.size()) offset = text.size();
    int paren = 0, bracket = 0, brace = 0;
    std::size_t i = offset;
    std::size_t active = 0;
    while (i > 0) {
        --i;
        char c = text[i];
        if (c == '"') {
            // skip string backwards
            std::size_t j = i;
            while (j > 0) {
                --j;
                if (text[j] == '"' ) {
                    // check if escaped by counting backslashes
                    std::size_t bs = 0;
                    std::size_t k = j;
                    while (k > 0 && text[k - 1] == '\\') { ++bs; --k; }
                    if (bs % 2 == 0) { i = j; break; }
                }
                if (j == 0) { i = 0; break; }
            }
            continue;
        }
        if (c == ')' ) { ++paren; continue; }
        if (c == ']') { ++bracket; continue; }
        if (c == '}') { ++brace; continue; }
        if (c == '(') {
            if (paren == 0 && bracket == 0 && brace == 0) {
                // found call open
                std::size_t end = i;
                while (end > 0 && std::isspace(static_cast<unsigned char>(text[end - 1]))) --end;
                std::size_t start = end;
                while (start > 0 && is_ident_char(text[start - 1])) --start;
                if (start == end) return ctx;
                ctx.name = text.substr(start, end - start);
                ctx.active_param = active;
                ctx.found = true;
                return ctx;
            }
            if (paren > 0) --paren;
            continue;
        }
        if (c == '[') { if (bracket > 0) --bracket; continue; }
        if (c == '{') { if (brace > 0) --brace; continue; }
        if (c == ',' && paren == 0 && bracket == 0 && brace == 0) {
            ++active;
        }
    }
    return ctx;
}

const builtin_signature* find_builtin(const std::string& name) {
    static const std::vector<builtin_signature> builtins = builtin_signatures();
    for (const auto& b : builtins) {
        if (b.name == name) return &b;
    }
    return nullptr;
}

std::string trimmed(std::string s) {
    std::size_t begin = 0;
    while (begin < s.size() &&
           std::isspace(static_cast<unsigned char>(s[begin])) != 0) {
        ++begin;
    }
    std::size_t end = s.size();
    while (end > begin &&
           std::isspace(static_cast<unsigned char>(s[end - 1])) != 0) {
        --end;
    }
    return s.substr(begin, end - begin);
}

// split a declaration label on top level commas only. a default expression can
// contain calls, lists and maps, so counting raw commas would invent parameters.
std::vector<std::string> source_parameters(const std::string& label) {
    std::vector<std::string> out;
    const std::size_t open = label.find('(');
    if (open == std::string::npos) return out;
    std::size_t close = label.size();
    int paren = 0, bracket = 0, brace = 0;
    bool in_string = false;
    for (std::size_t i = open + 1; i < label.size(); ++i) {
        const char c = label[i];
        if (in_string) {
            if (c == '\\' && i + 1 < label.size()) {
                ++i;
            } else if (c == '"') {
                in_string = false;
            }
            continue;
        }
        if (c == '"') {
            in_string = true;
            continue;
        }
        if (c == '(') ++paren;
        if (c == ')') {
            if (paren == 0) {
                close = i;
                break;
            }
            --paren;
        }
        if (c == '[') ++bracket;
        if (c == ']') --bracket;
        if (c == '{') ++brace;
        if (c == '}') --brace;
    }
    if (close == label.size()) return out;

    std::string current;
    in_string = false;
    paren = bracket = brace = 0;
    for (std::size_t i = open + 1; i < close; ++i) {
        const char c = label[i];
        if (in_string) {
            current.push_back(c);
            if (c == '\\' && i + 1 < close) {
                current.push_back(label[++i]);
            } else if (c == '"') {
                in_string = false;
            }
            continue;
        }
        if (c == '"') {
            in_string = true;
            current.push_back(c);
            continue;
        }
        if (c == '(') ++paren;
        if (c == ')') --paren;
        if (c == '[') ++bracket;
        if (c == ']') --bracket;
        if (c == '{') ++brace;
        if (c == '}') --brace;
        if (c == ',' && paren == 0 && bracket == 0 && brace == 0) {
            std::string part = trimmed(current);
            if (!part.empty()) out.push_back(std::move(part));
            current.clear();
            continue;
        }
        current.push_back(c);
    }
    std::string part = trimmed(current);
    if (!part.empty()) out.push_back(std::move(part));
    return out;
}

json_value make_signature(const std::string& label,
                          const std::vector<std::string>& labels,
                          std::size_t active_param) {
    json_value sig = json_value::make_object();
    sig.set("label", json_value::make_string(label));
    json_value params = json_value::make_array();
    for (std::size_t i = 0; i < labels.size(); ++i) {
        json_value p = json_value::make_object();
        p.set("label", json_value::make_string(labels[i]));
        params.push(std::move(p));
    }
    if (!labels.empty()) sig.set("parameters", std::move(params));
    sig.set("activeParameter", json_value::make_number(static_cast<double>(
        labels.empty() ? 0 : std::min(active_param, labels.size() - 1))));
    return sig;
}

json_value make_signature(const std::string& label, std::size_t param_count,
                          std::size_t active_param) {
    std::vector<std::string> labels;
    labels.reserve(param_count);
    for (std::size_t i = 0; i < param_count; ++i) {
        labels.push_back("arg" + std::to_string(i + 1));
    }
    return make_signature(label, labels, active_param);
}

} // namespace

json_value signature_help_at(const document& doc, const symbol_index& symbols,
                             std::size_t offset) {
    call_context ctx = find_call(doc.text(), offset);
    if (!ctx.found) return json_value::make_null();

    json_value sigs = json_value::make_array();

    // user-defined function/method/type
    const symbol* decl = symbols.resolve(ctx.name, offset);
    if (decl != nullptr && (decl->kind == symbol_kind::function ||
                            decl->kind == symbol_kind::method ||
                            decl->kind == symbol_kind::type)) {
        std::string label = decl->detail.empty() ? (decl->name + "(...)") : decl->detail;
        sigs.push(make_signature(label, source_parameters(label),
                                 ctx.active_param));
    }

    if (const builtin_signature* b = find_builtin(ctx.name)) {
        std::string label = b->name + "(";
        for (std::size_t i = 0; i < b->arity; ++i) {
            if (i) label += ", ";
            label += "arg" + std::to_string(i + 1);
        }
        label += ")";
        sigs.push(make_signature(label, b->arity, ctx.active_param));
    }

    if (const native_entry* n = native_by_name(ctx.name.c_str())) {
        std::string label = std::string(n->name) + "(";
        for (std::size_t i = 0; i < n->arity; ++i) {
            if (i) label += ", ";
            label += "arg" + std::to_string(i + 1);
        }
        label += ")";
        sigs.push(make_signature(label, n->arity, ctx.active_param));
    }

    if (sigs.items().empty()) return json_value::make_null();
    json_value out = json_value::make_object();
    out.set("signatures", std::move(sigs));
    out.set("activeSignature", json_value::make_number(0));
    out.set("activeParameter", json_value::make_number(static_cast<double>(ctx.active_param)));
    return out;
}

} // namespace lsp
} // namespace virex
