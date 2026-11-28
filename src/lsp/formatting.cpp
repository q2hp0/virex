#include "lsp/formatting.h"

#include "lsp/protocol.h"

#include <cctype>
#include <string>
#include <vector>

namespace virex {
namespace lsp {

namespace {

std::string trim_right(const std::string& s) {
    std::size_t end = s.size();
    while (end > 0 && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r')) --end;
    return s.substr(0, end);
}

std::string trim_left(const std::string& s) {
    std::size_t i = 0;
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
    return s.substr(i);
}


void count_braces(const std::string& line, int& delta) {
    bool in_string = false;
    bool escape = false;
    bool in_line_comment = false;
    for (std::size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (in_line_comment) break;
        if (in_string) {
            if (escape) { escape = false; continue; }
            if (c == '\\') { escape = true; continue; }
            if (c == '"') in_string = false;
            continue;
        }
        if (c == '#') { in_line_comment = true; continue; }
        if (c == '/' && i + 1 < line.size() && line[i + 1] == '/') { in_line_comment = true; continue; }
        if (c == '"') { in_string = true; continue; }
        if (c == '{') ++delta;
        else if (c == '}') --delta;
    }
}

int leading_closers(const std::string& line) {
    int closers = 0;
    for (char c : line) {
        if (c == ' ' || c == '\t') continue;
        if (c == '}') { ++closers; continue; }
        break;
    }
    return closers;
}

std::vector<std::string> split_lines(const std::string& src) {
    std::vector<std::string> lines;
    std::string cur;
    for (char c : src) {
        if (c == '\n') {
            lines.push_back(cur);
            cur.clear();
        } else {
            cur.push_back(c);
        }
    }
    if (!cur.empty() || lines.empty()) {
        lines.push_back(cur);
    }
    return lines;
}

} // namespace

std::string format_source(const std::string& src) {
    std::vector<std::string> lines;
    std::string cur;
    for (char c : src) {
        if (c == '\n') { lines.push_back(cur); cur.clear(); }
        else { cur.push_back(c); }
    }
    lines.push_back(cur);

    std::string out;
    int indent = 0;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        std::string trimmed = trim_right(lines[i]);
        std::string content = trim_left(trimmed);
        if (content.empty()) {
            // preserve empty line but no trailing spaces
            if (i + 1 < lines.size()) out += "\n";
            continue;
        }
        int closers = leading_closers(content);
        int line_indent = indent - closers;
        if (line_indent < 0) line_indent = 0;
        for (int k = 0; k < line_indent; ++k) out += "    ";
        out += content;
        if (i + 1 < lines.size()) out += "\n";
        int delta = 0;
        count_braces(lines[i], delta);
        indent += delta;
        if (indent < 0) indent = 0;
    }
    // ensure final newline
    if (out.empty() || out.back() != '\n') out += "\n";
    return out;
}

json_value format_document(const document& doc) {
    const std::string& src = doc.text();
    const std::string out = format_source(src);
    if (out == src) {
        return json_value::make_array();
    }

    json_value edit = json_value::make_object();
    text_range range;
    range.start = {0, 0};
    // end at end of document
    std::size_t last_line = 0;
    std::size_t last_col = 0;
    for (char c : src) {
        if (c == '\n') { ++last_line; last_col = 0; }
        else { ++last_col; }
    }
    range.end = {last_line, last_col};
    edit.set("range", range_to_json(range));
    edit.set("newText", json_value::make_string(out));
    json_value arr = json_value::make_array();
    arr.push(std::move(edit));
    return arr;
}

json_value format_document_range(const document& doc,
                                 const text_range& requested) {
    json_value out = json_value::make_array();
    const std::vector<std::string> before = split_lines(doc.text());
    const std::vector<std::string> after = split_lines(format_source(doc.text()));
    if (before.size() != after.size() || before.empty()) {
        return out;
    }

    std::size_t first = requested.start.line;
    if (requested.end.line < first || first >= before.size()) {
        return out;
    }
    // lsp ranges end exclusively. a range ending at column zero of the next
    // line therefore stops at the previous line.
    std::size_t last = requested.end.line;
    if (requested.end.character == 0) {
        if (last == first) {
            return out;
        }
        --last;
    }
    if (last >= before.size()) {
        last = before.size() - 1;
    }

    for (std::size_t line = first; line <= last; ++line) {
        if (before[line] == after[line]) {
            continue;
        }
        text_range range;
        range.start = {line, 0};
        range.end = {line, before[line].size()};
        json_value edit = json_value::make_object();
        edit.set("range", range_to_json(range));
        edit.set("newText", json_value::make_string(after[line]));
        out.push(std::move(edit));
    }
    return out;
}

} // namespace lsp
} // namespace virex
