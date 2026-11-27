#include "lsp/selection_range.h"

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

bool word_byte(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c == '_';
}

struct lexical_spans {
    std::vector<span> strings;
    std::vector<span> groups;
};

lexical_spans scan_spans(const std::string& src) {
    lexical_spans out;
    std::vector<std::pair<char, std::size_t>> opens;
    std::size_t at = 0;
    while (at < src.size()) {
        const char c = src[at];
        if (c == '#' || (c == '/' && at + 1 < src.size() && src[at + 1] == '/')) {
            while (at < src.size() && src[at] != '\n') {
                ++at;
            }
            continue;
        }
        if (c == '"') {
            const std::size_t begin = at++;
            bool escaped = false;
            while (at < src.size() && src[at] != '\n') {
                if (escaped) {
                    escaped = false;
                    ++at;
                    continue;
                }
                if (src[at] == '\\') {
                    escaped = true;
                    ++at;
                    continue;
                }
                const bool closed = src[at] == '"';
                ++at;
                if (closed) {
                    break;
                }
            }
            out.strings.push_back({begin, at});
            continue;
        }
        if (c == '(' || c == '[' || c == '{') {
            opens.push_back({c, at++});
            continue;
        }
        if (c == ')' || c == ']' || c == '}') {
            const char expected = c == ')' ? '(' : (c == ']' ? '[' : '{');
            if (!opens.empty() && opens.back().first == expected) {
                const std::size_t begin = opens.back().second;
                opens.pop_back();
                out.groups.push_back({begin, at + 1});
            }
            ++at;
            continue;
        }
        if (word_byte(c)) {
            while (at < src.size() && word_byte(src[at])) {
                ++at;
            }
            continue;
        }
        ++at;
    }
    return out;
}

bool same(const text_range& a, const text_range& b) {
    return a.start.line == b.start.line &&
           a.start.character == b.start.character &&
           a.end.line == b.end.line && a.end.character == b.end.character;
}

bool contains(const text_range& outer, const text_range& inner) {
    if (outer.start.line > inner.start.line) return false;
    if (outer.start.line == inner.start.line &&
        outer.start.character > inner.start.character) {
        return false;
    }
    if (outer.end.line < inner.end.line) return false;
    if (outer.end.line == inner.end.line &&
        outer.end.character < inner.end.character) {
        return false;
    }
    return true;
}

json_value make_selection(const std::vector<text_range>& chain,
                          std::size_t at) {
    json_value out = json_value::make_object();
    out.set("range", range_to_json(chain[at]));
    if (at + 1 < chain.size()) {
        out.set("parent", make_selection(chain, at + 1));
    }
    return out;
}

} // namespace

json_value selection_ranges(const document& doc,
                            const std::vector<text_position>& positions) {
    const lexical_spans lexical = scan_spans(doc.text());
    json_value out = json_value::make_array();

    for (const text_position& requested : positions) {
        std::size_t offset = 0;
        if (!doc.offset_at(requested, offset)) {
            out.push(json_value::make_null());
            continue;
        }

        std::vector<text_range> chain;
        auto add = [&](std::size_t begin, std::size_t length) {
            if (length == 0) {
                return;
            }
            const text_range range = doc.range_of(begin, length);
            if (!chain.empty() &&
                (same(chain.back(), range) || !contains(range, chain.back()))) {
                return;
            }
            chain.push_back(range);
        };

        const span* inside_string = nullptr;
        for (const span& candidate : lexical.strings) {
            if (candidate.begin <= offset && offset < candidate.end &&
                (inside_string == nullptr ||
                 candidate.end - candidate.begin <
                     inside_string->end - inside_string->begin)) {
                inside_string = &candidate;
            }
        }
        if (inside_string != nullptr) {
            add(inside_string->begin, inside_string->end - inside_string->begin);
        } else {
            std::size_t word_begin = 0;
            std::size_t word_length = 0;
            if (doc.word_at(offset, word_begin, word_length)) {
                add(word_begin, word_length);
            }
        }

        const span* inside_group = nullptr;
        for (const span& candidate : lexical.groups) {
            if (candidate.begin <= offset && offset < candidate.end &&
                (inside_group == nullptr || candidate.begin > inside_group->begin)) {
                inside_group = &candidate;
            }
        }
        if (inside_group != nullptr) {
            add(inside_group->begin, inside_group->end - inside_group->begin);
        }

        const std::size_t line = requested.line < doc.line_count()
                                     ? requested.line
                                     : doc.line_count() - 1;
        const std::size_t begin = doc.line_start(line);
        add(begin, doc.line_end(line) - begin);
        add(0, doc.text().size());

        if (chain.empty()) {
            out.push(json_value::make_null());
        } else {
            out.push(make_selection(chain, 0));
        }
    }
    return out;
}

} // namespace lsp
} // namespace virex
