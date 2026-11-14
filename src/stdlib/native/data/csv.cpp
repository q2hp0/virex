#include "stdlib/native/data/csv.h"

namespace virex {
namespace datax {

namespace {

bool needs_quotes(const std::string& field, char delimiter) {
    if (field.empty()) {
        return false;
    }
    for (char c : field) {
        if (c == delimiter || c == '"' || c == '\n' || c == '\r') {
            return true;
        }
    }
    return field.front() == ' ' || field.back() == ' ';
}

} // namespace

bool parse_csv(const std::string& text, char delimiter,
               std::vector<std::vector<std::string>>& rows) {
    rows.clear();
    if (text.empty()) {
        return true;
    }

    std::vector<std::string> row;
    std::string field;
    bool quoted = false;
    for (std::size_t at = 0; at < text.size(); ++at) {
        const char c = text[at];
        if (quoted) {
            if (c != '"') {
                field.push_back(c);
                continue;
            }
            if (at + 1 < text.size() && text[at + 1] == '"') {
                field.push_back('"');
                ++at;
                continue;
            }
            quoted = false;
            continue;
        }

        if (c == '"' && field.empty()) {
            quoted = true;
            continue;
        }
        if (c == delimiter) {
            row.push_back(field);
            field.clear();
            continue;
        }
        if (c == '\r') {
            continue;
        }
        if (c == '\n') {
            row.push_back(field);
            field.clear();
            rows.push_back(row);
            row.clear();
            continue;
        }
        field.push_back(c);
    }
    if (quoted) {
        rows.clear();
        return false;
    }
    if (!field.empty() || !row.empty()) {
        row.push_back(field);
        rows.push_back(row);
    }
    return true;
}

std::string build_csv(const std::vector<std::vector<std::string>>& rows,
                      char delimiter) {
    std::string out;
    for (std::size_t r = 0; r < rows.size(); ++r) {
        if (r != 0) {
            out.push_back('\n');
        }
        const std::vector<std::string>& row = rows[r];
        for (std::size_t f = 0; f < row.size(); ++f) {
            if (f != 0) {
                out.push_back(delimiter);
            }
            if (!needs_quotes(row[f], delimiter)) {
                out += row[f];
                continue;
            }
            out.push_back('"');
            for (char c : row[f]) {
                if (c == '"') {
                    out.push_back('"');
                }
                out.push_back(c);
            }
            out.push_back('"');
        }
    }
    return out;
}

} // namespace datax
} // namespace virex
