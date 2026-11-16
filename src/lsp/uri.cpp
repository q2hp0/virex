#include "lsp/uri.h"

#include <cctype>
#include <cstdlib>

namespace virex {
namespace lsp {

namespace {

int hex_digit(char c) {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

bool unreserved(unsigned char c) {
    return std::isalnum(c) != 0 || c == '-' || c == '.' || c == '_' ||
           c == '~' || c == '/';
}

} // namespace

bool is_file_uri(const std::string& uri) {
    return uri.size() >= 5 && uri.compare(0, 5, "file:") == 0;
}

std::string uri_to_path(const std::string& uri) {
    if (!is_file_uri(uri)) {
        return std::string();
    }
    std::size_t at = 5;
    // accept file:///path and file://localhost/path, but keep it strict about
    // a remote host because the source is always local to this process
    if (uri.compare(at, 2, "//") == 0) {
        at += 2;
        const std::size_t slash = uri.find('/', at);
        if (slash == std::string::npos) {
            return std::string();
        }
        const std::string host = uri.substr(at, slash - at);
        if (!host.empty() && host != "localhost") {
            return std::string();
        }
        at = slash;
    }

    std::string out;
    while (at < uri.size()) {
        const char c = uri[at];
        if (c == '%' && at + 2 < uri.size()) {
            const int high = hex_digit(uri[at + 1]);
            const int low = hex_digit(uri[at + 2]);
            if (high < 0 || low < 0) {
                return std::string();
            }
            out.push_back(static_cast<char>((high << 4) | low));
            at += 3;
        } else {
            out.push_back(c);
            ++at;
        }
    }
    if (out.empty()) {
        return std::string();
    }
    // a windows drive letter arrives as /C:/path through a uri
    if (out.size() >= 3 && out[0] == '/' && std::isalpha(
            static_cast<unsigned char>(out[1])) != 0 && out[2] == ':') {
        out.erase(out.begin());
    }
    return out;
}

std::string path_to_uri(const std::string& path) {
    static const char* hex = "0123456789ABCDEF";
    std::string out = "file://";
    std::size_t at = 0;
    if (path.empty() || path[0] != '/') {
        out += '/';
    }
    for (; at < path.size(); ++at) {
        const unsigned char c = static_cast<unsigned char>(path[at]);
        if (unreserved(c)) {
            out.push_back(static_cast<char>(c));
        } else {
            out.push_back('%');
            out.push_back(hex[(c >> 4) & 0xf]);
            out.push_back(hex[c & 0xf]);
        }
    }
    return out;
}

} // namespace lsp
} // namespace virex
