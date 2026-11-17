#include "stdlib/native/http/url.h"

#include <cstdint>

namespace virex {
namespace httpx {

namespace {

bool starts_with_ci(const std::string& text, const char* prefix) {
    std::size_t i = 0;
    for (; prefix[i] != '\0'; ++i) {
        if (i >= text.size()) {
            return false;
        }
        char a = text[i];
        char b = prefix[i];
        if (a >= 'A' && a <= 'Z') {
            a = static_cast<char>(a - 'A' + 'a');
        }
        if (b >= 'A' && b <= 'Z') {
            b = static_cast<char>(b - 'A' + 'a');
        }
        if (a != b) {
            return false;
        }
    }
    return true;
}

bool parse_port(const std::string& text, int& out, std::string& error) {
    if (text.empty()) {
        error = "port is empty";
        return false;
    }
    int value = 0;
    for (char c : text) {
        if (c < '0' || c > '9') {
            error = "port is not a number";
            return false;
        }
        value = value * 10 + (c - '0');
        if (value > 65535) {
            error = "port is out of range";
            return false;
        }
    }
    out = value;
    return true;
}

bool unreserved(unsigned char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
           (c >= '0' && c <= '9') || c == '-' || c == '.' || c == '_' ||
           c == '~';
}

int hex_digit(unsigned char c) {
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

// request lines and headers are built by concatenation, so any control byte
// in a url component would let a caller inject extra headers or a second
// request. reject them at parse time, which also covers redirect targets
// because resolve_location is reparsed through parse_url.
bool has_control_byte(const std::string& text) {
    for (char ch : text) {
        const unsigned char c = static_cast<unsigned char>(ch);
        if (c < 0x20 || c == 0x7f) {
            return true;
        }
    }
    return false;
}

} // namespace

std::string url_parts::authority() const {
    std::string out = host;
    if (out.find(':') != std::string::npos) {
        out = "[" + out + "]";
    }
    if (port != 80) {
        out += ":" + std::to_string(port);
    }
    return out;
}

bool parse_url(const std::string& url, url_parts& out, std::string& error) {
    if (starts_with_ci(url, "https://")) {
        error = "https is not supported, this build has no tls";
        return false;
    }
    if (!starts_with_ci(url, "http://")) {
        error = "url must start with http://";
        return false;
    }

    std::string rest = url.substr(7);
    const std::size_t authority_end = rest.find_first_of("/?#");
    const std::string authority = authority_end == std::string::npos
                                      ? rest
                                      : rest.substr(0, authority_end);
    std::string tail = authority_end == std::string::npos
                           ? std::string()
                           : rest.substr(authority_end);
    if (authority.empty()) {
        error = "url has no host";
        return false;
    }

    out = url_parts{};
    if (authority[0] == '[') {
        const std::size_t close = authority.find(']');
        if (close == std::string::npos) {
            error = "unterminated ipv6 host";
            return false;
        }
        out.host = authority.substr(1, close - 1);
        if (close + 1 < authority.size() && authority[close + 1] == ':') {
            if (!parse_port(authority.substr(close + 2), out.port, error)) {
                return false;
            }
        }
    } else {
        const std::size_t colon = authority.rfind(':');
        if (colon != std::string::npos) {
            out.host = authority.substr(0, colon);
            if (!parse_port(authority.substr(colon + 1), out.port, error)) {
                return false;
            }
        } else {
            out.host = authority;
        }
    }
    if (out.host.empty()) {
        error = "url has no host";
        return false;
    }
    if (out.port < 1) {
        error = "port is out of range";
        return false;
    }

    const std::size_t hash = tail.find('#');
    if (hash != std::string::npos) {
        out.fragment = tail.substr(hash + 1);
        tail.erase(hash);
    }
    const std::size_t question = tail.find('?');
    if (question != std::string::npos) {
        out.has_query = true;
        out.query = tail.substr(question + 1);
        tail.erase(question);
    }
    out.path = tail.empty() ? "/" : tail;
    out.target = out.path;
    if (out.has_query) {
        out.target += "?" + out.query;
    }
    if (has_control_byte(out.host) || has_control_byte(out.path)
        || has_control_byte(out.query) || has_control_byte(out.fragment)
        || has_control_byte(out.target)) {
        error = "url contains control characters";
        return false;
    }
    out.canonical = "http://" + out.authority() + out.target;
    return true;
}

std::string resolve_location(const url_parts& base, const std::string& location) {
    if (starts_with_ci(location, "http://") ||
        starts_with_ci(location, "https://")) {
        return location;
    }
    if (location.rfind("//", 0) == 0) {
        return "http:" + location;
    }
    if (!location.empty() && location[0] == '/') {
        return "http://" + base.authority() + location;
    }
    std::string directory = base.target;
    const std::size_t slash = directory.find_last_of('/');
    if (slash != std::string::npos) {
        directory.erase(slash + 1);
    } else {
        directory = "/";
    }
    return "http://" + base.authority() + directory + location;
}

std::string build_url(const url_parts& parts) {
    url_parts copy = parts;
    if (copy.scheme.empty()) {
        copy.scheme = "http";
    }
    if (copy.path.empty()) {
        copy.path = "/";
    }
    std::string out = copy.scheme + "://" + copy.authority() + copy.path;
    if (copy.has_query) {
        out += "?" + copy.query;
    }
    if (!copy.fragment.empty()) {
        out += "#" + copy.fragment;
    }
    return out;
}

std::string percent_decode(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (std::size_t at = 0; at < text.size(); ++at) {
        const char c = text[at];
        if (c == '+') {
            out.push_back(' ');
            continue;
        }
        if (c == '%' && at + 2 < text.size()) {
            const int high = hex_digit(static_cast<unsigned char>(text[at + 1]));
            const int low = hex_digit(static_cast<unsigned char>(text[at + 2]));
            if (high >= 0 && low >= 0) {
                out.push_back(static_cast<char>((high << 4) | low));
                at += 2;
                continue;
            }
        }
        out.push_back(c);
    }
    return out;
}

std::string percent_encode(const std::string& text) {
    static const char digits[] = "0123456789ABCDEF";
    std::string out;
    out.reserve(text.size());
    for (char raw : text) {
        const auto c = static_cast<unsigned char>(raw);
        if (unreserved(c)) {
            out.push_back(raw);
            continue;
        }
        out.push_back('%');
        out.push_back(digits[c >> 4]);
        out.push_back(digits[c & 0x0fu]);
    }
    return out;
}

} // namespace httpx
} // namespace virex
