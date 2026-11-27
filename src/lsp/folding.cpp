#include "lsp/folding.h"

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

namespace virex {
namespace lsp {

namespace {

struct open_brace {
    std::size_t line = 0;
    std::size_t byte = 0;
};

struct fold_item {
    std::size_t start_line = 0;
    std::size_t start_character = 0;
    std::size_t end_line = 0;
    std::size_t end_character = 0;
    const char* kind = "region";
};

// only a comment that begins the line starts a comment run. trailing comments
// are skipped by the brace scan instead, so they never open a fold by themselves.
std::size_t comment_start(const std::string& line) {
    std::size_t at = 0;
    while (at < line.size() &&
           (line[at] == ' ' || line[at] == '\t' || line[at] == '\r')) {
        ++at;
    }
    if (at >= line.size()) {
        return std::string::npos;
    }
    if (line[at] == '#') {
        return at;
    }
    if (line[at] == '/' && at + 1 < line.size() && line[at + 1] == '/') {
        return at;
    }
    return std::string::npos;
}

text_position at_byte(const document& doc, std::size_t line,
                      std::size_t byte) {
    return doc.position_at(doc.line_start(line) + byte);
}

void push_range(std::vector<fold_item>& items, const text_position& start,
                const text_position& end, const char* kind) {
    items.push_back({start.line, start.character, end.line, end.character, kind});
}

} // namespace

json_value folding_ranges(const document& doc) {
    std::vector<fold_item> items;
    std::vector<open_brace> braces;

    bool in_comments = false;
    std::size_t comment_begin_line = 0;
    std::size_t comment_begin_byte = 0;
    std::size_t comment_last_line = 0;

    auto flush_comments = [&]() {
        if (!in_comments || comment_last_line <= comment_begin_line) {
            return;
        }
        push_range(items, at_byte(doc, comment_begin_line, comment_begin_byte),
                   doc.position_at(doc.line_end(comment_last_line)), "comment");
    };

    for (std::size_t line = 0; line < doc.line_count(); ++line) {
        const std::string text = doc.line_text(line);

        const std::size_t at = comment_start(text);
        if (at == std::string::npos) {
            flush_comments();
            in_comments = false;
        } else {
            if (!in_comments) {
                comment_begin_line = line;
                comment_begin_byte = at;
            }
            comment_last_line = line;
            in_comments = true;
        }

        bool in_string = false;
        bool escaped = false;
        for (std::size_t i = 0; i < text.size(); ++i) {
            const char c = text[i];
            if (in_string) {
                if (escaped) {
                    escaped = false;
                } else if (c == '\\') {
                    escaped = true;
                } else if (c == '"') {
                    in_string = false;
                }
                continue;
            }
            if (c == '"') {
                in_string = true;
                continue;
            }
            if (c == '#' || (c == '/' && i + 1 < text.size() &&
                             text[i + 1] == '/')) {
                break;
            }
            if (c == '{') {
                braces.push_back({line, i});
                continue;
            }
            if (c == '}' && !braces.empty()) {
                const open_brace open = braces.back();
                braces.pop_back();
                push_range(items, at_byte(doc, open.line, open.byte),
                           at_byte(doc, line, i + 1), "region");
            }
        }
    }
    flush_comments();

    // an unclosed block is still useful to fold while the user is typing it.
    if (!braces.empty() && doc.line_count() > 0) {
        const std::size_t last = doc.line_count() - 1;
        const text_position end = doc.position_at(doc.line_end(last));
        for (const open_brace& open : braces) {
            push_range(items, at_byte(doc, open.line, open.byte), end, "region");
        }
    }

    std::stable_sort(items.begin(), items.end(),
                     [](const fold_item& a, const fold_item& b) {
                         if (a.start_line != b.start_line) {
                             return a.start_line < b.start_line;
                         }
                         if (a.start_character != b.start_character) {
                             return a.start_character < b.start_character;
                         }
                         if (a.end_line != b.end_line) {
                             return a.end_line < b.end_line;
                         }
                         return a.end_character < b.end_character;
                     });

    json_value out = json_value::make_array();
    for (const fold_item& item : items) {
        json_value range = json_value::make_object();
        range.set("startLine", json_value::make_number(static_cast<double>(item.start_line)));
        range.set("startCharacter", json_value::make_number(static_cast<double>(item.start_character)));
        range.set("endLine", json_value::make_number(static_cast<double>(item.end_line)));
        range.set("endCharacter", json_value::make_number(static_cast<double>(item.end_character)));
        range.set("kind", json_value::make_string(item.kind));
        out.push(std::move(range));
    }
    return out;
}

} // namespace lsp
} // namespace virex
