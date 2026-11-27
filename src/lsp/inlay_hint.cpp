#include "lsp/inlay_hint.h"

#include <cctype>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace virex {
namespace lsp {

namespace {

struct span {
    std::size_t begin = 0;
    std::size_t end = 0;
};

bool ident_start(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

bool ident_body(char c) {
    return ident_start(c) || (c >= '0' && c <= '9');
}

bool space(char c) {
    return std::isspace(static_cast<unsigned char>(c)) != 0;
}

std::string trim(const std::string& text) {
    std::size_t begin = 0;
    while (begin < text.size() && space(text[begin])) {
        ++begin;
    }
    std::size_t end = text.size();
    while (end > begin && space(text[end - 1])) {
        --end;
    }
    return text.substr(begin, end - begin);
}

// the declaration detail is a collapsed copy of the source line, so the same
// delimiter rules as signature help apply here.
std::vector<std::string> parameter_names(const std::string& detail) {
    const std::size_t open = detail.find('(');
    if (open == std::string::npos) {
        return {};
    }
    int paren = 0;
    int bracket = 0;
    int brace = 0;
    bool in_string = false;
    std::size_t close = detail.size();
    for (std::size_t i = open + 1; i < detail.size(); ++i) {
        const char c = detail[i];
        if (in_string) {
            if (c == '\\' && i + 1 < detail.size()) {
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
        if (c == '(') {
            ++paren;
        } else if (c == ')') {
            if (paren == 0) {
                close = i;
                break;
            }
            --paren;
        } else if (c == '[') {
            ++bracket;
        } else if (c == ']') {
            --bracket;
        } else if (c == '{') {
            ++brace;
        } else if (c == '}') {
            --brace;
        }
    }
    if (close == detail.size()) {
        return {};
    }

    std::vector<std::string> out;
    std::string part;
    paren = bracket = brace = 0;
    in_string = false;
    for (std::size_t i = open + 1; i < close; ++i) {
        const char c = detail[i];
        if (in_string) {
            part.push_back(c);
            if (c == '\\' && i + 1 < close) {
                part.push_back(detail[++i]);
            } else if (c == '"') {
                in_string = false;
            }
            continue;
        }
        if (c == '"') {
            in_string = true;
            part.push_back(c);
            continue;
        }
        if (c == '(') ++paren;
        if (c == ')') --paren;
        if (c == '[') ++bracket;
        if (c == ']') --bracket;
        if (c == '{') ++brace;
        if (c == '}') --brace;
        if (c == ',' && paren == 0 && bracket == 0 && brace == 0) {
            out.push_back(trim(part));
            part.clear();
            continue;
        }
        part.push_back(c);
    }
    out.push_back(trim(part));

    std::vector<std::string> names;
    for (const std::string& raw : out) {
        std::string name;
        int depth = 0;
        bool quoted = false;
        for (std::size_t i = 0; i < raw.size(); ++i) {
            const char c = raw[i];
            if (quoted) {
                if (c == '\\' && i + 1 < raw.size()) {
                    ++i;
                } else if (c == '"') {
                    quoted = false;
                }
                continue;
            }
            if (c == '"') {
                quoted = true;
                continue;
            }
            if (c == '(' || c == '[' || c == '{') ++depth;
            if (c == ')' || c == ']' || c == '}') --depth;
            if (depth == 0 && (c == ':' || c == '=')) {
                break;
            }
            name.push_back(c);
        }
        name = trim(name);
        if (name.empty() || !ident_start(name[0])) {
            continue;
        }
        bool valid = true;
        for (const char c : name) {
            if (!ident_body(c)) {
                valid = false;
                break;
            }
        }
        if (valid) {
            names.push_back(name);
        }
    }
    return names;
}

bool parse_arguments(const std::string& src, std::size_t open,
                     std::vector<span>& args, std::size_t& close) {
    int paren = 0;
    int bracket = 0;
    int brace = 0;
    bool in_string = false;
    bool escaped = false;
    std::size_t begin = open + 1;
    std::size_t at = open + 1;
    while (at < src.size()) {
        const char c = src[at];
        if (in_string) {
            if (escaped) {
                escaped = false;
            } else if (c == '\\') {
                escaped = true;
            } else if (c == '"') {
                in_string = false;
            }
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
            in_string = true;
            ++at;
            continue;
        }
        if (c == '(') {
            ++paren;
        } else if (c == ')') {
            if (paren == 0) {
                close = at;
                args.push_back({begin, at});
                return true;
            }
            --paren;
        } else if (c == '[') {
            ++bracket;
        } else if (c == ']') {
            --bracket;
        } else if (c == '{') {
            ++brace;
        } else if (c == '}') {
            --brace;
        } else if (c == ',' && paren == 0 && bracket == 0 && brace == 0) {
            args.push_back({begin, at});
            begin = at + 1;
        }
        ++at;
    }
    return false;
}

bool before(const text_position& a, const text_position& b) {
    if (a.line != b.line) {
        return a.line < b.line;
    }
    return a.character < b.character;
}

bool in_range(const text_position& at, const text_range& range) {
    return !before(at, range.start) && before(at, range.end);
}

} // namespace

json_value inlay_hints(const document& doc, const symbol_index& symbols,
                       const text_range* range) {
    json_value out = json_value::make_array();
    const std::string& src = doc.text();
    std::size_t at = 0;

    auto add_hint = [&](std::size_t offset, const std::string& label) {
        const text_position position = doc.position_at(offset);
        if (range != nullptr && !in_range(position, *range)) {
            return;
        }
        json_value hint = json_value::make_object();
        hint.set("position", position_to_json(position));
        hint.set("label", json_value::make_string(label));
        hint.set("kind", json_value::make_number(2));
        out.push(std::move(hint));
    };

    while (at < src.size()) {
        const char c = src[at];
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
        if (!ident_start(c)) {
            ++at;
            continue;
        }

        const std::size_t name_begin = at;
        while (at < src.size() && ident_body(src[at])) {
            ++at;
        }
        const std::size_t name_end = at;
        std::size_t open = at;
        while (open < src.size() && space(src[open])) {
            ++open;
        }
        if (open >= src.size() || src[open] != '(') {
            continue;
        }

        const std::string name = src.substr(name_begin, name_end - name_begin);
        if (name == "if" || name == "while" || name == "for" ||
            name == "match" || name == "catch" || name == "fn") {
            continue;
        }
        const symbol* decl = symbols.resolve(name, name_begin);
        if (decl == nullptr || decl->offset == name_begin ||
            (decl->kind != symbol_kind::function &&
             decl->kind != symbol_kind::method)) {
            continue;
        }
        std::vector<std::string> names = parameter_names(decl->detail);
        if (decl->kind == symbol_kind::method && !names.empty() &&
            names.front() == "self") {
            names.erase(names.begin());
        }
        if (names.empty()) {
            continue;
        }

        std::vector<span> args;
        std::size_t close = 0;
        if (!parse_arguments(src, open, args, close) ||
            args.size() > names.size()) {
            continue;
        }
        for (std::size_t i = 0; i < args.size(); ++i) {
            std::size_t begin = args[i].begin;
            while (begin < args[i].end && space(src[begin])) {
                ++begin;
            }
            if (begin >= args[i].end) {
                continue;
            }
            add_hint(begin, names[i] + ": ");
        }
    }
    return out;
}

} // namespace lsp
} // namespace virex
