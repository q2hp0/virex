#ifndef GOCPP_STD_NET_URL_URL_HPP
#define GOCPP_STD_NET_URL_URL_HPP

// net/url for c++ emitted by the go to c++ compiler.
//
// this is a direct port of go's net/url: the same shouldEscape table, the same
// escape/unescape state machine (including the %25 exception for IPv6 zone
// identifiers and the InvalidHostError for raw host bytes), the same
// getScheme/parseAuthority/parseHost/setPath split, the same RFC 3986
// ResolveReference and resolvePath, and the same sorted Values encoding.
//
// URL and Userinfo are value records addressed through pointers, like the go
// types. Values is go's map[string][]string, so ordinary map operations work
// on it as well as the Get/Set/Add/Del/Has/Encode methods.


#include <algorithm>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

namespace gocpp {

// ---------------------------------------------------------------- escaping

enum url_encoding {
    url_encode_path = 1,
    url_encode_path_segment,
    url_encode_host,
    url_encode_zone,
    url_encode_user_password,
    url_encode_query_component,
    url_encode_fragment,
};

inline bool url_is_hex(std::uint8_t c) {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')
        || (c >= 'A' && c <= 'F');
}

inline std::uint8_t url_unhex(std::uint8_t c) {
    if (c >= '0' && c <= '9') {
        return static_cast<std::uint8_t>(c - '0');
    }
    if (c >= 'a' && c <= 'f') {
        return static_cast<std::uint8_t>(c - 'a' + 10);
    }
    return static_cast<std::uint8_t>(c - 'A' + 10);
}

inline bool url_should_escape(std::uint8_t c, int mode) {
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
        || (c >= '0' && c <= '9')) {
        return false;
    }
    if (mode == url_encode_host || mode == url_encode_zone) {
        switch (c) {
        case '!': case '$': case '&': case '\'': case '(': case ')':
        case '*': case '+': case ',': case ';': case '=': case ':':
        case '[': case ']': case '<': case '>': case '"':
            return false;
        default:
            break;
        }
    }
    switch (c) {
    case '-': case '_': case '.': case '~':
        return false;
    case '$': case '&': case '+': case ',': case '/': case ':': case ';':
    case '=': case '?': case '@':
        switch (mode) {
        case url_encode_path:
            return c == '?';
        case url_encode_path_segment:
            return c == '/' || c == ';' || c == ',' || c == '?';
        case url_encode_user_password:
            return c == '@' || c == '/' || c == '?' || c == ':';
        case url_encode_query_component:
            return true;
        case url_encode_fragment:
            return false;
        default:
            break;
        }
        break;
    default:
        break;
    }
    if (mode == url_encode_fragment) {
        switch (c) {
        case '!': case '(': case ')': case '*':
            return false;
        default:
            break;
        }
    }
    return true;
}

// url_quote mirrors strconv.Quote for the short byte strings that appear in
// the net/url error messages.
inline std::string url_quote(const std::string& s) {
    std::string out = "\"";
    std::size_t i = 0;
    while (i < s.size()) {
        const std::uint8_t b = static_cast<std::uint8_t>(s[i]);
        if (b == '"' || b == '\\') {
            out.push_back('\\');
            out.push_back(static_cast<char>(b));
            i += 1;
            continue;
        }
        if (b < 0x80) {
            if (is_print_rune(static_cast<std::int64_t>(b))) {
                out.push_back(static_cast<char>(b));
            } else {
                switch (b) {
                case '\a': out += "\\a"; break;
                case '\b': out += "\\b"; break;
                case '\f': out += "\\f"; break;
                case '\n': out += "\\n"; break;
                case '\r': out += "\\r"; break;
                case '\t': out += "\\t"; break;
                case '\v': out += "\\v"; break;
                default: {
                    static const char* hex = "0123456789abcdef";
                    out += "\\x";
                    out.push_back(hex[b >> 4]);
                    out.push_back(hex[b & 15]);
                    break;
                }
                }
            }
            i += 1;
            continue;
        }
        // decode one utf-8 rune
        std::int64_t cp = 0;
        std::size_t width = 0;
        if ((b & 0xe0) == 0xc0 && i + 1 < s.size()
            && (static_cast<std::uint8_t>(s[i + 1]) & 0xc0) == 0x80) {
            cp = ((b & 0x1f) << 6)
                | (static_cast<std::uint8_t>(s[i + 1]) & 0x3f);
            width = 2;
        } else if ((b & 0xf0) == 0xe0 && i + 2 < s.size()
            && (static_cast<std::uint8_t>(s[i + 1]) & 0xc0) == 0x80
            && (static_cast<std::uint8_t>(s[i + 2]) & 0xc0) == 0x80) {
            cp = ((b & 0x0f) << 12)
                | ((static_cast<std::uint8_t>(s[i + 1]) & 0x3f) << 6)
                | (static_cast<std::uint8_t>(s[i + 2]) & 0x3f);
            width = 3;
        } else if ((b & 0xf8) == 0xf0 && i + 3 < s.size()
            && (static_cast<std::uint8_t>(s[i + 1]) & 0xc0) == 0x80
            && (static_cast<std::uint8_t>(s[i + 2]) & 0xc0) == 0x80
            && (static_cast<std::uint8_t>(s[i + 3]) & 0xc0) == 0x80) {
            cp = ((b & 0x07) << 18)
                | ((static_cast<std::uint8_t>(s[i + 1]) & 0x3f) << 12)
                | ((static_cast<std::uint8_t>(s[i + 2]) & 0x3f) << 6)
                | (static_cast<std::uint8_t>(s[i + 3]) & 0x3f);
            width = 4;
        }
        // utf8.DecodeRuneInString rejects overlong forms, surrogates, and
        // code points past the last plane; each rejected byte is quoted on its
        // own as \xNN, exactly like strconv.Quote.
        const bool overlong = (width == 2 && cp < 0x80)
            || (width == 3 && cp < 0x800)
            || (width == 4 && cp < 0x10000);
        if (width == 0 || overlong || cp > 0x10ffff
            || (cp >= 0xd800 && cp <= 0xdfff)) {
            static const char* hex = "0123456789abcdef";
            out += "\\x";
            out.push_back(hex[b >> 4]);
            out.push_back(hex[b & 15]);
            i += 1;
            continue;
        }
        if (is_print_rune(cp)) {
            out.append(s, i, width);
        } else if (cp < 0x10000) {
            static const char* hex = "0123456789abcdef";
            out += "\\u";
            int shift = 12;
            while (shift >= 0) {
                out.push_back(hex[(cp >> shift) & 15]);
                shift -= 4;
            }
        } else {
            static const char* hex = "0123456789abcdef";
            out += "\\U";
            int shift = 28;
            while (shift >= 0) {
                out.push_back(hex[(cp >> shift) & 15]);
                shift -= 4;
            }
        }
        i += width;
    }
    out.push_back('"');
    return out;
}

inline std::string url_escape(const std::string& s, int mode) {
    std::int64_t space_count = 0;
    std::int64_t hex_count = 0;
    std::size_t i = 0;
    while (i < s.size()) {
        const std::uint8_t c = static_cast<std::uint8_t>(s[i]);
        if (url_should_escape(c, mode)) {
            if (c == ' ' && mode == url_encode_query_component) {
                space_count += 1;
            } else {
                hex_count += 1;
            }
        }
        i += 1;
    }
    if (space_count == 0 && hex_count == 0) {
        return s;
    }
    std::string out;
    out.reserve(s.size() + static_cast<std::size_t>(2 * hex_count));
    static const char* upper = "0123456789ABCDEF";
    i = 0;
    while (i < s.size()) {
        const std::uint8_t c = static_cast<std::uint8_t>(s[i]);
        if (c == ' ' && mode == url_encode_query_component) {
            out.push_back('+');
        } else if (url_should_escape(c, mode)) {
            out.push_back('%');
            out.push_back(upper[c >> 4]);
            out.push_back(upper[c & 15]);
        } else {
            out.push_back(static_cast<char>(c));
        }
        i += 1;
    }
    return out;
}

inline Error url_escape_error(const std::string& text) {
    return new_error("invalid URL escape " + url_quote(text));
}

inline Error url_invalid_host_error(const std::string& text) {
    return new_error("invalid character " + url_quote(text) + " in host name");
}

// url_unescape is go's unescape. the escape error carries the offending bytes,
// truncated to three, exactly like go slices s[i:] then s[:3].
inline std::tuple<std::string, Error> url_unescape(const std::string& in,
                                                   int mode) {
    const std::string s = in;
    std::int64_t n = 0;
    bool has_plus = false;
    std::size_t i = 0;
    while (i < s.size()) {
        const std::uint8_t c = static_cast<std::uint8_t>(s[i]);
        if (c == '%') {
            n += 1;
            if (i + 2 >= s.size() || !url_is_hex(static_cast<std::uint8_t>(s[i + 1]))
                || !url_is_hex(static_cast<std::uint8_t>(s[i + 2]))) {
                std::string bad = s.substr(i);
                if (bad.size() > 3) {
                    bad = bad.substr(0, 3);
                }
                return std::make_tuple(std::string(), url_escape_error(bad));
            }
            if (mode == url_encode_host
                && url_unhex(static_cast<std::uint8_t>(s[i + 1])) < 8
                && s.compare(i, 3, "%25") != 0) {
                return std::make_tuple(std::string(),
                    url_escape_error(s.substr(i, 3)));
            }
            if (mode == url_encode_zone) {
                const std::uint8_t v = static_cast<std::uint8_t>(
                    (url_unhex(static_cast<std::uint8_t>(s[i + 1])) << 4)
                    | url_unhex(static_cast<std::uint8_t>(s[i + 2])));
                if (s.compare(i, 3, "%25") != 0 && v != ' '
                    && url_should_escape(v, url_encode_host)) {
                    return std::make_tuple(std::string(),
                        url_escape_error(s.substr(i, 3)));
                }
            }
            i += 3;
            continue;
        }
        if (c == '+') {
            has_plus = mode == url_encode_query_component;
            i += 1;
            continue;
        }
        if ((mode == url_encode_host || mode == url_encode_zone) && c < 0x80
            && url_should_escape(c, mode)) {
            return std::make_tuple(std::string(),
                url_invalid_host_error(s.substr(i, 1)));
        }
        i += 1;
    }
    if (n == 0 && !has_plus) {
        return std::make_tuple(s, Error{});
    }
    std::string out;
    out.reserve(s.size() - static_cast<std::size_t>(2 * n));
    i = 0;
    while (i < s.size()) {
        const std::uint8_t c = static_cast<std::uint8_t>(s[i]);
        if (c == '%') {
            out.push_back(static_cast<char>(
                (url_unhex(static_cast<std::uint8_t>(s[i + 1])) << 4)
                | url_unhex(static_cast<std::uint8_t>(s[i + 2]))));
            i += 3;
            continue;
        }
        if (c == '+') {
            out.push_back(mode == url_encode_query_component ? ' ' : '+');
        } else {
            out.push_back(static_cast<char>(c));
        }
        i += 1;
    }
    return std::make_tuple(out, Error{});
}

// ---------------------------------------------------------------- userinfo

struct GoUserinfo {
    std::string username;
    std::string password;
    bool password_set = false;
};

inline GoUserinfo* url_user(const std::string& username) {
    auto* u = new GoUserinfo();
    u->username = username;
    return u;
}

inline GoUserinfo* url_user_password(const std::string& username,
                                     const std::string& password) {
    auto* u = new GoUserinfo();
    u->username = username;
    u->password = password;
    u->password_set = true;
    return u;
}

inline std::string url_userinfo_username(const GoUserinfo* u) {
    return u == nullptr ? std::string() : u->username;
}

inline std::tuple<std::string, bool> url_userinfo_password(
    const GoUserinfo* u) {
    if (u == nullptr) {
        return std::make_tuple(std::string(), false);
    }
    return std::make_tuple(u->password, u->password_set);
}

inline std::string url_userinfo_string(const GoUserinfo* u) {
    if (u == nullptr) {
        return std::string();
    }
    std::string s = url_escape(u->username, url_encode_user_password);
    if (u->password_set) {
        s += ":";
        s += url_escape(u->password, url_encode_user_password);
    }
    return s;
}

// --------------------------------------------------------------------- url

struct GoURL {
    std::string scheme;
    std::string opaque;
    GoUserinfo* user = nullptr;
    std::string host;
    std::string path;
    std::string raw_path;
    bool omit_host = false;
    bool force_query = false;
    std::string raw_query;
    std::string fragment;
    std::string raw_fragment;
};

inline void url_require(const GoURL* u) {
    if (u == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
}

inline bool url_valid_optional_port(const std::string& port) {
    if (port.empty()) {
        return true;
    }
    if (port[0] != ':') {
        return false;
    }
    std::size_t i = 1;
    while (i < port.size()) {
        const std::uint8_t b = static_cast<std::uint8_t>(port[i]);
        if (b < '0' || b > '9') {
            return false;
        }
        i += 1;
    }
    return true;
}

inline bool url_valid_userinfo(const std::string& s) {
    std::size_t i = 0;
    while (i < s.size()) {
        const std::uint8_t r = static_cast<std::uint8_t>(s[i]);
        i += 1;
        if ((r >= 'A' && r <= 'Z') || (r >= 'a' && r <= 'z')
            || (r >= '0' && r <= '9')) {
            continue;
        }
        switch (r) {
        case '-': case '.': case '_': case ':': case '~': case '!':
        case '$': case '&': case '\'': case '(': case ')': case '*':
        case '+': case ',': case ';': case '=': case '%': case '@':
            continue;
        default:
            return false;
        }
    }
    return true;
}

inline bool url_valid_encoded(const std::string& s, int mode) {
    std::size_t i = 0;
    while (i < s.size()) {
        const std::uint8_t b = static_cast<std::uint8_t>(s[i]);
        i += 1;
        switch (b) {
        case '!': case '$': case '&': case '\'': case '(': case ')':
        case '*': case '+': case ',': case ';': case '=': case ':':
        case '@': case '[': case ']': case '%':
            continue;
        default:
            if (url_should_escape(b, mode)) {
                return false;
            }
        }
    }
    return true;
}

inline std::string url_escaped_path(const GoURL* u) {
    url_require(u);
    if (!u->raw_path.empty()
        && url_valid_encoded(u->raw_path, url_encode_path)) {
        auto r = url_unescape(u->raw_path, url_encode_path);
        if (std::get<1>(r).is_nil() && std::get<0>(r) == u->path) {
            return u->raw_path;
        }
    }
    if (u->path == "*") {
        return "*";
    }
    return url_escape(u->path, url_encode_path);
}

inline std::string url_escaped_fragment(const GoURL* u) {
    url_require(u);
    if (!u->raw_fragment.empty()
        && url_valid_encoded(u->raw_fragment, url_encode_fragment)) {
        auto r = url_unescape(u->raw_fragment, url_encode_fragment);
        if (std::get<1>(r).is_nil() && std::get<0>(r) == u->fragment) {
            return u->raw_fragment;
        }
    }
    return url_escape(u->fragment, url_encode_fragment);
}

// url_set_path sets Path and, when the raw escaping differs from the default,
// RawPath. it returns the first unescape error.
inline Error url_set_path(GoURL* u, const std::string& p) {
    auto r = url_unescape(p, url_encode_path);
    if (!std::get<1>(r).is_nil()) {
        return std::get<1>(r);
    }
    u->path = std::get<0>(r);
    if (url_escape(u->path, url_encode_path) == p) {
        u->raw_path.clear();
    } else {
        u->raw_path = p;
    }
    return Error{};
}

inline Error url_set_fragment(GoURL* u, const std::string& f) {
    auto r = url_unescape(f, url_encode_fragment);
    if (!std::get<1>(r).is_nil()) {
        return std::get<1>(r);
    }
    u->fragment = std::get<0>(r);
    if (url_escape(u->fragment, url_encode_fragment) == f) {
        u->raw_fragment.clear();
    } else {
        u->raw_fragment = f;
    }
    return Error{};
}

// url_get_scheme returns the scheme and the remainder, or an error for an
// empty scheme.
inline std::tuple<std::string, std::string, Error> url_get_scheme(
    const std::string& raw) {
    std::size_t i = 0;
    while (i < raw.size()) {
        const std::uint8_t c = static_cast<std::uint8_t>(raw[i]);
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) {
            i += 1;
            continue;
        }
        if ((c >= '0' && c <= '9') || c == '+' || c == '-' || c == '.') {
            if (i == 0) {
                return std::make_tuple(std::string(), raw, Error{});
            }
            i += 1;
            continue;
        }
        if (c == ':') {
            if (i == 0) {
                return std::make_tuple(std::string(), std::string(),
                    new_error("missing protocol scheme"));
            }
            return std::make_tuple(raw.substr(0, i), raw.substr(i + 1),
                                   Error{});
        }
        return std::make_tuple(std::string(), raw, Error{});
    }
    return std::make_tuple(std::string(), raw, Error{});
}

inline bool url_string_contains_ctl_byte(const std::string& s) {
    std::size_t i = 0;
    while (i < s.size()) {
        const std::uint8_t b = static_cast<std::uint8_t>(s[i]);
        if (b < ' ' || b == 0x7f) {
            return true;
        }
        i += 1;
    }
    return false;
}

inline std::tuple<std::string, Error> url_parse_host(const std::string& host) {
    std::size_t zone = std::string::npos;
    if (!host.empty() && host[0] == '[') {
        const std::size_t i = host.rfind(']');
        if (i == std::string::npos) {
            return std::make_tuple(std::string(),
                new_error("missing ']' in host"));
        }
        const std::string colon_port = host.substr(i + 1);
        if (!url_valid_optional_port(colon_port)) {
            return std::make_tuple(std::string(),
                new_error("invalid port " + url_quote(colon_port)
                          + " after host"));
        }
        zone = host.substr(0, i).find("%25");
        if (zone != std::string::npos) {
            auto h1 = url_unescape(host.substr(0, zone), url_encode_host);
            if (!std::get<1>(h1).is_nil()) {
                return std::make_tuple(std::string(), std::get<1>(h1));
            }
            auto h2 = url_unescape(host.substr(zone, i - zone),
                                   url_encode_zone);
            if (!std::get<1>(h2).is_nil()) {
                return std::make_tuple(std::string(), std::get<1>(h2));
            }
            auto h3 = url_unescape(host.substr(i), url_encode_host);
            if (!std::get<1>(h3).is_nil()) {
                return std::make_tuple(std::string(), std::get<1>(h3));
            }
            return std::make_tuple(std::get<0>(h1) + std::get<0>(h2)
                                   + std::get<0>(h3), Error{});
        }
    } else {
        const std::size_t i = host.rfind(':');
        if (i != std::string::npos) {
            const std::string colon_port = host.substr(i);
            if (!url_valid_optional_port(colon_port)) {
                return std::make_tuple(std::string(),
                    new_error("invalid port " + url_quote(colon_port)
                              + " after host"));
            }
        }
    }
    return url_unescape(host, url_encode_host);
}

inline std::tuple<GoUserinfo*, std::string, Error> url_parse_authority(
    const std::string& authority) {
    const std::size_t at = authority.rfind('@');
    std::string host;
    if (at == std::string::npos) {
        auto h = url_parse_host(authority);
        if (!std::get<1>(h).is_nil()) {
            return std::make_tuple(nullptr, std::string(), std::get<1>(h));
        }
        return std::make_tuple(nullptr, std::get<0>(h), Error{});
    }
    auto h = url_parse_host(authority.substr(at + 1));
    if (!std::get<1>(h).is_nil()) {
        return std::make_tuple(nullptr, std::string(), std::get<1>(h));
    }
    host = std::get<0>(h);
    const std::string userinfo = authority.substr(0, at);
    if (!url_valid_userinfo(userinfo)) {
        return std::make_tuple(nullptr, std::string(),
            new_error("net/url: invalid userinfo"));
    }
    if (userinfo.find(':') == std::string::npos) {
        auto u = url_unescape(userinfo, url_encode_user_password);
        if (!std::get<1>(u).is_nil()) {
            return std::make_tuple(nullptr, std::string(), std::get<1>(u));
        }
        return std::make_tuple(url_user(std::get<0>(u)), host, Error{});
    }
    const std::size_t colon = userinfo.find(':');
    const std::string username = userinfo.substr(0, colon);
    const std::string password = userinfo.substr(colon + 1);
    auto un = url_unescape(username, url_encode_user_password);
    if (!std::get<1>(un).is_nil()) {
        return std::make_tuple(nullptr, std::string(), std::get<1>(un));
    }
    auto pw = url_unescape(password, url_encode_user_password);
    if (!std::get<1>(pw).is_nil()) {
        return std::make_tuple(nullptr, std::string(), std::get<1>(pw));
    }
    return std::make_tuple(url_user_password(std::get<0>(un), std::get<0>(pw)),
                           host, Error{});
}

// url_parse is the internal parse. the returned error is the inner error;
// url_parse_public wraps it in the "parse %q: ..." form.
inline std::tuple<GoURL*, Error> url_parse_inner(const std::string& raw,
                                                 bool via_request) {
    if (url_string_contains_ctl_byte(raw)) {
        return std::make_tuple(nullptr,
            new_error("net/url: invalid control character in URL"));
    }
    if (raw.empty() && via_request) {
        return std::make_tuple(nullptr, new_error("empty url"));
    }
    auto* url = new GoURL();
    if (raw == "*") {
        url->path = "*";
        return std::make_tuple(url, Error{});
    }
    auto scheme = url_get_scheme(raw);
    if (!std::get<2>(scheme).is_nil()) {
        return std::make_tuple(nullptr, std::get<2>(scheme));
    }
    url->scheme = std::get<0>(scheme);
    std::string rest = std::get<1>(scheme);
    {
        std::string lower;
        std::size_t i = 0;
        while (i < url->scheme.size()) {
            const char c = url->scheme[i];
            lower.push_back(c >= 'A' && c <= 'Z'
                ? static_cast<char>(c - 'A' + 'a') : c);
            i += 1;
        }
        url->scheme = lower;
    }
    if (!rest.empty() && rest.back() == '?') {
        std::int64_t q = 0;
        std::size_t i = 0;
        while (i < rest.size()) {
            if (rest[i] == '?') {
                q += 1;
            }
            i += 1;
        }
        if (q == 1) {
            url->force_query = true;
            rest.pop_back();
        } else {
            const std::size_t cut = rest.find('?');
            url->raw_query = rest.substr(cut + 1);
            rest = rest.substr(0, cut);
        }
    } else {
        const std::size_t cut = rest.find('?');
        if (cut != std::string::npos) {
            url->raw_query = rest.substr(cut + 1);
            rest = rest.substr(0, cut);
        }
    }
    if (rest.empty() || rest[0] != '/') {
        if (!url->scheme.empty()) {
            url->opaque = rest;
            return std::make_tuple(url, Error{});
        }
        if (via_request) {
            return std::make_tuple(nullptr,
                new_error("invalid URI for request"));
        }
        const std::size_t slash = rest.find('/');
        const std::string segment = slash == std::string::npos
            ? rest : rest.substr(0, slash);
        if (segment.find(':') != std::string::npos) {
            return std::make_tuple(nullptr,
                new_error("first path segment in URL cannot contain colon"));
        }
    }
    const bool has_double_slash = rest.size() >= 2 && rest[0] == '/'
        && rest[1] == '/';
    const bool triple = rest.size() >= 3 && rest[0] == '/'
        && rest[1] == '/' && rest[2] == '/';
    if ((!url->scheme.empty() || (!via_request && !triple))
        && has_double_slash) {
        std::string authority = rest.substr(2);
        rest.clear();
        const std::size_t slash = authority.find('/');
        if (slash != std::string::npos) {
            rest = authority.substr(slash);
            authority = authority.substr(0, slash);
        }
        auto a = url_parse_authority(authority);
        if (!std::get<2>(a).is_nil()) {
            return std::make_tuple(nullptr, std::get<2>(a));
        }
        url->user = std::get<0>(a);
        url->host = std::get<1>(a);
    } else if (!url->scheme.empty() && !rest.empty() && rest[0] == '/') {
        url->omit_host = true;
    }
    const Error path_err = url_set_path(url, rest);
    if (!path_err.is_nil()) {
        return std::make_tuple(nullptr, path_err);
    }
    return std::make_tuple(url, Error{});
}

inline Error url_parse_error(const std::string& op, const std::string& raw,
                             const Error& inner) {
    return new_error(op + " " + url_quote(raw) + ": " + inner.msg);
}

// url_parse_public is url.Parse: split the fragment first, parse the rest, and
// then set the fragment on success.
inline std::tuple<GoURL*, Error> url_parse_public(const std::string& raw) {
    const std::size_t hash = raw.find('#');
    const std::string u = hash == std::string::npos ? raw : raw.substr(0, hash);
    const std::string frag = hash == std::string::npos
        ? std::string() : raw.substr(hash + 1);
    auto r = url_parse_inner(u, false);
    if (!std::get<1>(r).is_nil()) {
        return std::make_tuple(nullptr,
            url_parse_error("parse", u, std::get<1>(r)));
    }
    GoURL* url = std::get<0>(r);
    if (frag.empty()) {
        return std::make_tuple(url, Error{});
    }
    const Error ferr = url_set_fragment(url, frag);
    if (!ferr.is_nil()) {
        return std::make_tuple(nullptr,
            url_parse_error("parse", raw, ferr));
    }
    return std::make_tuple(url, Error{});
}

inline std::tuple<GoURL*, Error> url_parse_request_uri(
    const std::string& raw) {
    auto r = url_parse_inner(raw, true);
    if (!std::get<1>(r).is_nil()) {
        return std::make_tuple(nullptr,
            url_parse_error("parse", raw, std::get<1>(r)));
    }
    return r;
}

inline std::string url_string(const GoURL* u) {
    url_require(u);
    std::string buf;
    if (!u->scheme.empty()) {
        buf += u->scheme;
        buf += ':';
    }
    if (!u->opaque.empty()) {
        buf += u->opaque;
    } else {
        if (!u->scheme.empty() || !u->host.empty() || u->user != nullptr) {
            if (u->omit_host && u->host.empty() && u->user == nullptr) {
                // omit the empty host
            } else {
                if (!u->host.empty() || !u->path.empty()
                    || u->user != nullptr) {
                    buf += "//";
                }
                if (u->user != nullptr) {
                    buf += url_userinfo_string(u->user);
                    buf += '@';
                }
                if (!u->host.empty()) {
                    buf += url_escape(u->host, url_encode_host);
                }
            }
        }
        const std::string p = url_escaped_path(u);
        if (!p.empty() && p[0] != '/' && !u->host.empty()) {
            buf += '/';
        }
        if (buf.empty()) {
            const std::size_t slash = p.find('/');
            const std::string segment = slash == std::string::npos
                ? p : p.substr(0, slash);
            if (segment.find(':') != std::string::npos) {
                buf += "./";
            }
        }
        buf += p;
    }
    if (u->force_query || !u->raw_query.empty()) {
        buf += '?';
        buf += u->raw_query;
    }
    if (!u->fragment.empty()) {
        buf += '#';
        buf += url_escaped_fragment(u);
    }
    return buf;
}

inline std::string url_redacted(const GoURL* u) {
    url_require(u);
    GoURL ru = *u;
    auto pw = url_userinfo_password(ru.user);
    if (std::get<1>(pw)) {
        ru.user = url_user_password(url_userinfo_username(ru.user), "xxxxx");
    }
    return url_string(&ru);
}

inline std::tuple<std::string, std::string> url_split_host_port(
    const std::string& host_port) {
    std::string host = host_port;
    std::string port;
    const std::size_t colon = host_port.rfind(':');
    if (colon != std::string::npos
        && url_valid_optional_port(host_port.substr(colon))) {
        host = host_port.substr(0, colon);
        port = host_port.substr(colon + 1);
    }
    if (host.size() >= 2 && host.front() == '[' && host.back() == ']') {
        host = host.substr(1, host.size() - 2);
    }
    return std::make_tuple(host, port);
}

inline std::string url_hostname(const GoURL* u) {
    url_require(u);
    return std::get<0>(url_split_host_port(u->host));
}

inline std::string url_port(const GoURL* u) {
    url_require(u);
    return std::get<1>(url_split_host_port(u->host));
}

inline bool url_is_abs(const GoURL* u) {
    url_require(u);
    return !u->scheme.empty();
}

// ---------------------------------------------------------------- values

using GoValues = Map<std::string, Slice<std::string>>;

inline std::string url_values_get(const GoValues& v,
                                  const std::string& key) {
    const Slice<std::string> vs = map_get(v, key);
    if (vs.len == 0) {
        return std::string();
    }
    return vs[0];
}

inline void url_values_set(GoValues v, const std::string& key,
                           const std::string& value) {
    auto buf = std::make_shared<std::vector<std::string>>();
    buf->push_back(value);
    v.ensure()[key] = Slice<std::string>(buf, 0, 1, 1);
}

inline void url_values_add(GoValues v, const std::string& key,
                           const std::string& value) {
    const Slice<std::string> old = map_get(v, key);
    auto buf = std::make_shared<std::vector<std::string>>();
    buf->reserve(old.len + 1);
    std::size_t i = 0;
    while (i < old.len) {
        buf->push_back(old[i]);
        i += 1;
    }
    buf->push_back(value);
    v.ensure()[key] = Slice<std::string>(buf, 0, buf->size(), buf->size());
}

inline void url_values_del(GoValues v, const std::string& key) {
    v.ensure().erase(key);
}

inline bool url_values_has(const GoValues& v, const std::string& key) {
    return map_has(v, key);
}

inline std::string url_values_encode(const GoValues& v) {
    if (v.size() == 0) {
        return std::string();
    }
    std::map<std::string, Slice<std::string>> sorted;
    for (const auto& item : *v.data) {
        sorted.emplace(item.first, item.second);
    }
    std::string buf;
    for (const auto& item : sorted) {
        const std::string key = url_escape(item.first,
                                          url_encode_query_component);
        const Slice<std::string>& vs = item.second;
        std::size_t i = 0;
        while (i < vs.len) {
            if (!buf.empty()) {
                buf += '&';
            }
            buf += key;
            buf += '=';
            buf += url_escape(vs[i], url_encode_query_component);
            i += 1;
        }
    }
    return buf;
}

inline Error url_parse_query_into(GoValues& m, const std::string& query) {
    Error first{};
    std::string rest = query;
    while (!rest.empty()) {
        const std::size_t amp = rest.find('&');
        std::string key = amp == std::string::npos
            ? rest : rest.substr(0, amp);
        rest = amp == std::string::npos ? std::string() : rest.substr(amp + 1);
        if (key.find(';') != std::string::npos) {
            if (first.is_nil()) {
                first = new_error("invalid semicolon separator in query");
            }
            continue;
        }
        if (key.empty()) {
            continue;
        }
        const std::size_t eq = key.find('=');
        std::string value;
        if (eq != std::string::npos) {
            value = key.substr(eq + 1);
            key = key.substr(0, eq);
        }
        auto k = url_unescape(key, url_encode_query_component);
        if (!std::get<1>(k).is_nil()) {
            if (first.is_nil()) {
                first = std::get<1>(k);
            }
            continue;
        }
        auto val = url_unescape(value, url_encode_query_component);
        if (!std::get<1>(val).is_nil()) {
            if (first.is_nil()) {
                first = std::get<1>(val);
            }
            continue;
        }
        url_values_add(m, std::get<0>(k), std::get<0>(val));
    }
    return first;
}

inline std::tuple<GoValues, Error> url_parse_query(const std::string& query) {
    GoValues m = make_map<std::string, Slice<std::string>>();
    const Error err = url_parse_query_into(m, query);
    return std::make_tuple(m, err);
}

inline GoValues url_query(const GoURL* u) {
    url_require(u);
    auto r = url_parse_query(u->raw_query);
    return std::get<0>(r);
}

inline std::string url_request_uri(const GoURL* u) {
    url_require(u);
    std::string result = u->opaque;
    if (result.empty()) {
        result = url_escaped_path(u);
        if (result.empty()) {
            result = "/";
        }
    } else if (result.size() >= 2 && result[0] == '/' && result[1] == '/') {
        result = u->scheme + ":" + result;
    }
    if (u->force_query || !u->raw_query.empty()) {
        result += "?";
        result += u->raw_query;
    }
    return result;
}

// -------------------------------------------------------------- resolution

inline std::string url_resolve_path(const std::string& base,
                                    const std::string& ref) {
    std::string full;
    if (ref.empty()) {
        full = base;
    } else if (ref[0] != '/') {
        const std::size_t i = base.rfind('/');
        full = (i == std::string::npos ? std::string() : base.substr(0, i + 1))
            + ref;
    } else {
        full = ref;
    }
    if (full.empty()) {
        return std::string();
    }
    std::string dst = "/";
    bool first = true;
    std::string remaining = full;
    std::string elem;
    bool found = true;
    while (found) {
        const std::size_t slash = remaining.find('/');
        if (slash == std::string::npos) {
            elem = remaining;
            remaining.clear();
            found = false;
        } else {
            elem = remaining.substr(0, slash);
            remaining = remaining.substr(slash + 1);
            found = true;
        }
        if (elem == ".") {
            first = false;
            continue;
        }
        if (elem == "..") {
            const std::string str = dst.substr(1);
            const std::size_t index = str.rfind('/');
            dst = "/";
            if (index == std::string::npos) {
                first = true;
            } else {
                dst += str.substr(0, index);
            }
            continue;
        }
        if (!first) {
            dst += '/';
        }
        dst += elem;
        first = false;
    }
    if (elem == "." || elem == "..") {
        dst += '/';
    }
    if (dst.size() > 1 && dst[1] == '/') {
        dst = dst.substr(1);
    }
    return dst;
}

inline GoURL* url_resolve_reference(const GoURL* u, const GoURL* ref) {
    url_require(u);
    url_require(ref);
    auto* url = new GoURL(*ref);
    if (ref->scheme.empty()) {
        url->scheme = u->scheme;
    }
    if (!ref->scheme.empty() || !ref->host.empty() || ref->user != nullptr) {
        url_set_path(url, url_resolve_path(url_escaped_path(ref),
                                           std::string()));
        return url;
    }
    if (!ref->opaque.empty()) {
        url->user = nullptr;
        url->host.clear();
        url->path.clear();
        return url;
    }
    if (ref->path.empty() && !ref->force_query && ref->raw_query.empty()) {
        url->raw_query = u->raw_query;
        if (ref->fragment.empty()) {
            url->fragment = u->fragment;
            url->raw_fragment = u->raw_fragment;
        }
    }
    if (ref->path.empty() && !u->opaque.empty()) {
        url->opaque = u->opaque;
        url->user = nullptr;
        url->host.clear();
        url->path.clear();
        return url;
    }
    url->host = u->host;
    url->user = u->user;
    url_set_path(url, url_resolve_path(url_escaped_path(u),
                                       url_escaped_path(ref)));
    return url;
}

inline std::tuple<GoURL*, Error> url_parse(const GoURL* u,
                                           const std::string& ref) {
    auto r = url_parse_public(ref);
    if (!std::get<1>(r).is_nil()) {
        return std::make_tuple(nullptr, std::get<1>(r));
    }
    return std::make_tuple(url_resolve_reference(u, std::get<0>(r)), Error{});
}

// url_join_path joins the escaped path of u with elem and cleans the result.
inline GoURL* url_join_path(const GoURL* u, Slice<std::string> elem) {
    url_require(u);
    std::vector<std::string> parts;
    parts.push_back(url_escaped_path(u));
    std::size_t i = 0;
    while (i < elem.len) {
        parts.push_back(elem[i]);
        i += 1;
    }
    std::string p;
    if (parts[0].empty() || parts[0][0] != '/') {
        std::vector<std::string> adjusted = parts;
        adjusted[0] = "/" + adjusted[0];
        auto joined = make_slice<std::string>(adjusted.size());
        i = 0;
        while (i < adjusted.size()) {
            joined[i] = adjusted[i];
            i += 1;
        }
        p = path_join(joined);
        p = p.substr(1);
    } else {
        auto joined = make_slice<std::string>(parts.size());
        i = 0;
        while (i < parts.size()) {
            joined[i] = parts[i];
            i += 1;
        }
        p = path_join(joined);
    }
    const std::string& last = parts.back();
    if (!last.empty() && last.back() == '/'
        && (p.empty() || p.back() != '/')) {
        p += '/';
    }
    auto* url = new GoURL(*u);
    url_set_path(url, p);
    return url;
}

inline std::tuple<std::string, Error> url_package_join_path(
    const std::string& base, Slice<std::string> elem) {
    auto r = url_parse_public(base);
    if (!std::get<1>(r).is_nil()) {
        return std::make_tuple(std::string(), std::get<1>(r));
    }
    GoURL* joined = url_join_path(std::get<0>(r), elem);
    return std::make_tuple(url_string(joined), Error{});
}

// -------------------------------------------------- value-receiver adapters
//
// Go allows a method with a pointer receiver to be called through an
// addressable value, and url.URL is usually held by value. These adapters let
// the emitter pass the record directly without spelling & at every call site.

inline std::string url_string(const GoURL& u) { return url_string(&u); }
inline std::string url_redacted(const GoURL& u) { return url_redacted(&u); }
inline std::string url_escaped_path(const GoURL& u) {
    return url_escaped_path(&u);
}
inline std::string url_escaped_fragment(const GoURL& u) {
    return url_escaped_fragment(&u);
}
inline std::string url_request_uri(const GoURL& u) {
    return url_request_uri(&u);
}
inline std::string url_hostname(const GoURL& u) { return url_hostname(&u); }
inline std::string url_port(const GoURL& u) { return url_port(&u); }
inline bool url_is_abs(const GoURL& u) { return url_is_abs(&u); }
inline GoValues url_query(const GoURL& u) { return url_query(&u); }
inline GoURL* url_resolve_reference(const GoURL& u, const GoURL* ref) {
    return url_resolve_reference(&u, ref);
}
inline GoURL* url_join_path(const GoURL& u, Slice<std::string> elem) {
    return url_join_path(&u, elem);
}
inline std::tuple<GoURL*, Error> url_parse(const GoURL& u,
                                           const std::string& ref) {
    return url_parse(&u, ref);
}

// url_make_url builds a URL from the eleven exported fields in declaration
// order. the checker treats url.URL{...} as a struct literal, and the emitter
// fills unset fields with their zero values before calling this helper.
inline GoURL url_make_url(std::string scheme, std::string opaque,
                          GoUserinfo* user, std::string host,
                          std::string path, std::string raw_path,
                          bool omit_host, bool force_query,
                          std::string raw_query, std::string fragment,
                          std::string raw_fragment) {
    GoURL u;
    u.scheme = std::move(scheme);
    u.opaque = std::move(opaque);
    u.user = user;
    u.host = std::move(host);
    u.path = std::move(path);
    u.raw_path = std::move(raw_path);
    u.omit_host = omit_host;
    u.force_query = force_query;
    u.raw_query = std::move(raw_query);
    u.fragment = std::move(fragment);
    u.raw_fragment = std::move(raw_fragment);
    return u;
}

inline void write_value(std::ostream& out, const GoUserinfo&) {
    out << "{}";
}

inline void write_value(std::ostream& out, const GoURL&) {
    out << "{}";
}

} // namespace gocpp

#endif // GOCPP_STD_NET_URL_URL_HPP
