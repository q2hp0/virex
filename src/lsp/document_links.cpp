#include "lsp/document_links.h"

#include "lsp/protocol.h"
#include "lsp/uri.h"

#include <string>
#include <utility>
#include <vector>

namespace virex {
namespace lsp {

namespace {

bool word_byte(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c == '_';
}

void skip_line(const std::string& src, std::size_t& at) {
    while (at < src.size() && src[at] != '\n') {
        ++at;
    }
}

void skip_string(const std::string& src, std::size_t& at) {
    ++at; // opening quote
    bool escaped = false;
    while (at < src.size() && src[at] != '\n') {
        const char c = src[at];
        if (escaped) {
            escaped = false;
            ++at;
            continue;
        }
        if (c == '\\') {
            escaped = true;
            ++at;
            continue;
        }
        ++at;
        if (c == '"') {
            return;
        }
    }
}

std::string unescape_path(const std::string& text) {
    std::string out;
    bool escaped = false;
    for (const char c : text) {
        if (escaped) {
            out.push_back(c);
            escaped = false;
            continue;
        }
        if (c == '\\') {
            escaped = true;
            continue;
        }
        out.push_back(c);
    }
    if (escaped) {
        out.push_back('\\');
    }
    return out;
}

std::string normalize_path(const std::string& path) {
    const bool absolute = !path.empty() && path[0] == '/';
    std::vector<std::string> parts;
    std::size_t at = 0;
    while (at < path.size()) {
        const std::size_t slash = path.find('/', at);
        const std::string part = slash == std::string::npos
                                     ? path.substr(at)
                                     : path.substr(at, slash - at);
        if (!part.empty() && part != ".") {
            if (part == ".." && !parts.empty() && parts.back() != "..") {
                parts.pop_back();
            } else if (part == ".." && !absolute) {
                parts.push_back(part);
            } else if (part != "..") {
                parts.push_back(part);
            }
        }
        if (slash == std::string::npos) {
            break;
        }
        at = slash + 1;
    }

    std::string out = absolute ? "/" : std::string();
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (i > 0) {
            out += '/';
        }
        out += parts[i];
    }
    if (out.empty()) {
        out = absolute ? "/" : ".";
    }
    return out;
}

} // namespace

json_value document_links(const document& doc) {
    json_value out = json_value::make_array();
    const std::string& src = doc.text();

    std::string base;
    const std::string doc_path = uri_to_path(doc.uri());
    if (!doc_path.empty()) {
        const std::size_t slash = doc_path.find_last_of('/');
        if (slash != std::string::npos) {
            base = doc_path.substr(0, slash + 1);
        }
    }

    std::size_t at = 0;
    while (at < src.size()) {
        const char c = src[at];
        if (c == '#' || (c == '/' && at + 1 < src.size() && src[at + 1] == '/')) {
            skip_line(src, at);
            continue;
        }
        if (c == '"') {
            skip_string(src, at);
            continue;
        }
        if (!word_byte(c)) {
            ++at;
            continue;
        }

        std::size_t end = at;
        while (end < src.size() && word_byte(src[end])) {
            ++end;
        }
        const bool is_import = src.compare(at, end - at, "import") == 0;
        at = end;
        if (!is_import) {
            continue;
        }

        while (at < src.size() &&
               (src[at] == ' ' || src[at] == '\t' || src[at] == '\r')) {
            ++at;
        }
        if (at >= src.size() || src[at] != '"') {
            continue;
        }

        const std::size_t begin = ++at;
        bool escaped = false;
        bool closed = false;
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
            if (src[at] == '"') {
                closed = true;
                break;
            }
            ++at;
        }
        if (!closed) {
            continue;
        }

        const std::size_t finish = at;
        at = finish + 1;
        const std::string relative = unescape_path(src.substr(begin, finish - begin));
        if (relative.empty()) {
            continue;
        }
        std::string resolved = relative;
        if (!base.empty() && relative[0] != '/') {
            resolved = base + relative;
        }
        resolved = normalize_path(resolved);

        json_value link = json_value::make_object();
        link.set("range", range_to_json(doc.range_of(begin, finish - begin)));
        link.set("target", json_value::make_string(path_to_uri(resolved)));
        out.push(std::move(link));
    }
    return out;
}

} // namespace lsp
} // namespace virex
