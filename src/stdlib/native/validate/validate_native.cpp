#include "stdlib/native/validate/validate_native.h"

#include "stdlib/native/native_util.h"

#include <cctype>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace virex {

namespace {

using native::want_text;

bool letter(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

bool digit(char c) { return c >= '0' && c <= '9'; }

bool alnum(char c) { return letter(c) || digit(c); }

bool hex(char c) {
    return digit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

std::string strip_separators(const std::string& source, const char* extra) {
    std::string out;
    out.reserve(source.size());
    for (char c : source) {
        bool skip = c == ' ' || c == '-' || c == '_';
        for (const char* p = extra; *p != '\0'; ++p) {
            if (c == *p) {
                skip = true;
            }
        }
        if (!skip) {
            out.push_back(c);
        }
    }
    return out;
}

// dotted quad with no leading zeros. the parsed word is returned so ipv6 can
// reuse the same rules for an embedded address.
bool parse_ipv4(const std::string& source, std::uint32_t* out) {
    std::uint32_t address = 0;
    std::size_t start = 0;
    int parts = 0;
    while (true) {
        const std::size_t at = source.find('.', start);
        const std::string part =
            at == std::string::npos ? source.substr(start)
                                    : source.substr(start, at - start);
        if (part.empty() || part.size() > 3) {
            return false;
        }
        if (part.size() > 1 && part[0] == '0') {
            return false;
        }
        int value = 0;
        for (char c : part) {
            if (!digit(c)) {
                return false;
            }
            value = value * 10 + (c - '0');
        }
        if (value > 255) {
            return false;
        }
        address = (address << 8) | static_cast<std::uint32_t>(value);
        ++parts;
        if (at == std::string::npos) {
            break;
        }
        start = at + 1;
    }
    if (parts != 4) {
        return false;
    }
    if (out != nullptr) {
        *out = address;
    }
    return true;
}

bool split_groups(const std::string& side, std::vector<std::string>& out) {
    if (side.empty()) {
        return true;
    }
    std::size_t start = 0;
    while (true) {
        const std::size_t at = side.find(':', start);
        const std::string part =
            at == std::string::npos ? side.substr(start)
                                    : side.substr(start, at - start);
        if (part.empty()) {
            return false;
        }
        out.push_back(part);
        if (at == std::string::npos) {
            break;
        }
        start = at + 1;
    }
    return true;
}

// counts 16 bit groups, with a trailing ipv4 address counting as two. the
// caller then compares the count against eight, or against less than eight
// when a double colon compresses at least one group.
bool group_count(const std::vector<std::string>& parts, int& count,
                 bool allow_ipv4) {
    for (std::size_t i = 0; i < parts.size(); ++i) {
        const std::string& part = parts[i];
        if (part.find('.') != std::string::npos) {
            if (!allow_ipv4 || i + 1 != parts.size() ||
                !parse_ipv4(part, nullptr)) {
                return false;
            }
            count += 2;
            continue;
        }
        if (part.size() > 4) {
            return false;
        }
        for (char c : part) {
            if (!hex(c)) {
                return false;
            }
        }
        ++count;
    }
    return true;
}

bool parse_ipv6(const std::string& source) {
    if (source.empty() || source.find('%') != std::string::npos) {
        return false;
    }
    const std::size_t compress = source.find("::");
    const bool has_compress = compress != std::string::npos;
    if (has_compress && source.find("::", compress + 2) != std::string::npos) {
        return false;
    }

    std::vector<std::string> left;
    std::vector<std::string> right;
    if (has_compress) {
        if (!split_groups(source.substr(0, compress), left) ||
            !split_groups(source.substr(compress + 2), right)) {
            return false;
        }
    } else if (!split_groups(source, left)) {
        return false;
    }

    int count = 0;
    if (!group_count(left, count, !has_compress) ||
        !group_count(right, count, true)) {
        return false;
    }
    return has_compress ? count < 8 : count == 8;
}

bool valid_domain(const std::string& source) {
    if (source.empty()) {
        return false;
    }
    std::string name = source;
    if (name.back() == '.') {
        name.pop_back();
    }
    if (name.empty() || name.size() > 253) {
        return false;
    }
    std::size_t start = 0;
    while (true) {
        const std::size_t at = name.find('.', start);
        const std::string label =
            at == std::string::npos ? name.substr(start)
                                    : name.substr(start, at - start);
        if (label.empty() || label.size() > 63) {
            return false;
        }
        if (label.front() == '-' || label.back() == '-') {
            return false;
        }
        for (char c : label) {
            if (!alnum(c) && c != '-') {
                return false;
            }
        }
        if (at == std::string::npos) {
            break;
        }
        start = at + 1;
    }
    return true;
}

bool valid_email(const std::string& source) {
    if (source.empty() || source.size() > 254) {
        return false;
    }
    const std::size_t at = source.rfind('@');
    if (at == std::string::npos || at == 0 || at + 1 >= source.size()) {
        return false;
    }
    if (source.find('@') != at) {
        return false;
    }
    const std::string local = source.substr(0, at);
    if (local.size() > 64 || local.front() == '.' || local.back() == '.') {
        return false;
    }
    bool last_dot = false;
    for (char c : local) {
        if (c == '.') {
            if (last_dot) {
                return false;
            }
            last_dot = true;
            continue;
        }
        last_dot = false;
        if (alnum(c)) {
            continue;
        }
        switch (c) {
        case '!':
        case '#':
        case '$':
        case '%':
        case '&':
        case '\'':
        case '*':
        case '+':
        case '-':
        case '/':
        case '=':
        case '?':
        case '^':
        case '_':
        case '`':
        case '{':
        case '|':
        case '}':
        case '~':
            break;
        default:
            return false;
        }
    }
    return valid_domain(source.substr(at + 1));
}

bool valid_mac(const std::string& source) {
    if (source.empty()) {
        return false;
    }
    const char separator = source.find(':') != std::string::npos ? ':' : '-';
    std::size_t start = 0;
    int groups = 0;
    while (true) {
        const std::size_t at = source.find(separator, start);
        const std::string part =
            at == std::string::npos ? source.substr(start)
                                    : source.substr(start, at - start);
        if (part.size() != 2 || !hex(part[0]) || !hex(part[1])) {
            return false;
        }
        ++groups;
        if (at == std::string::npos) {
            break;
        }
        start = at + 1;
    }
    return groups == 6 || groups == 8;
}

bool valid_url(const std::string& source) {
    const std::size_t marker = source.find("://");
    if (marker == std::string::npos || marker == 0) {
        return false;
    }
    for (char c : source) {
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
            return false;
        }
        if (static_cast<unsigned char>(c) < 0x20) {
            return false;
        }
    }
    std::string scheme = source.substr(0, marker);
    if (!letter(scheme[0])) {
        return false;
    }
    for (char c : scheme) {
        if (!alnum(c) && c != '+' && c != '-' && c != '.') {
            return false;
        }
    }
    for (char& c : scheme) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    if (scheme != "http" && scheme != "https" && scheme != "ftp" &&
        scheme != "ftps" && scheme != "ws" && scheme != "wss") {
        return false;
    }

    const std::size_t authority_start = marker + 3;
    const std::size_t authority_end = source.find_first_of("/?#", authority_start);
    const std::string authority =
        authority_end == std::string::npos
            ? source.substr(authority_start)
            : source.substr(authority_start, authority_end - authority_start);
    if (authority.empty()) {
        return false;
    }
    if (authority.find('@') != std::string::npos) {
        return false;
    }

    std::string host = authority;
    std::string port;
    bool has_port = false;
    if (host.front() == '[') {
        const std::size_t close = host.find(']');
        if (close == std::string::npos) {
            return false;
        }
        if (!parse_ipv6(host.substr(1, close - 1))) {
            return false;
        }
        if (close + 1 < host.size()) {
            if (host[close + 1] != ':') {
                return false;
            }
            has_port = true;
            port = host.substr(close + 2);
        }
    } else {
        const std::size_t colon = host.find(':');
        if (colon != std::string::npos) {
            if (host.find(':', colon + 1) != std::string::npos) {
                return false;
            }
            has_port = true;
            port = host.substr(colon + 1);
            host = host.substr(0, colon);
        }
        if (host.empty()) {
            return false;
        }
        if (!valid_domain(host) && !parse_ipv4(host, nullptr)) {
            return false;
        }
    }
    if (has_port) {
        if (port.empty() || port.size() > 5) {
            return false;
        }
        int value = 0;
        for (char c : port) {
            if (!digit(c)) {
                return false;
            }
            value = value * 10 + (c - '0');
        }
        if (value < 1 || value > 65535) {
            return false;
        }
    }
    return true;
}

bool valid_luhn(const std::string& source) {
    const std::string digits = strip_separators(source, "");
    if (digits.size() < 2 || digits.size() > 19) {
        return false;
    }
    int sum = 0;
    bool double_digit = false;
    for (std::size_t i = digits.size(); i > 0; --i) {
        const char c = digits[i - 1];
        if (!digit(c)) {
            return false;
        }
        int value = c - '0';
        if (double_digit) {
            value *= 2;
            if (value > 9) {
                value -= 9;
            }
        }
        sum += value;
        double_digit = !double_digit;
    }
    return sum % 10 == 0;
}

bool valid_iban(const std::string& source) {
    const std::string body = strip_separators(source, "");
    if (body.size() < 15 || body.size() > 34) {
        return false;
    }
    if (!letter(body[0]) || !letter(body[1]) || !digit(body[2]) ||
        !digit(body[3])) {
        return false;
    }
    int remainder = 0;
    for (std::size_t i = 0; i < body.size(); ++i) {
        const char c = body[(i + 4) % body.size()];
        if (digit(c)) {
            remainder = (remainder * 10 + (c - '0')) % 97;
        } else if (letter(c)) {
            const int value =
                (c >= 'a' && c <= 'z') ? c - 'a' + 10 : c - 'A' + 10;
            remainder = (remainder * 10 + value / 10) % 97;
            remainder = (remainder * 10 + value % 10) % 97;
        } else {
            return false;
        }
    }
    return remainder == 1;
}

bool valid_isbn10(const std::string& source) {
    const std::string body = strip_separators(source, "");
    if (body.size() != 10) {
        return false;
    }
    int sum = 0;
    for (std::size_t i = 0; i < 10; ++i) {
        int value = 0;
        const char c = body[i];
        if (digit(c)) {
            value = c - '0';
        } else if (i == 9 && (c == 'x' || c == 'X')) {
            value = 10;
        } else {
            return false;
        }
        sum += (10 - static_cast<int>(i)) * value;
    }
    return sum % 11 == 0;
}

bool valid_isbn13(const std::string& source) {
    const std::string body = strip_separators(source, "");
    if (body.size() != 13) {
        return false;
    }
    int sum = 0;
    for (std::size_t i = 0; i < 13; ++i) {
        if (!digit(body[i])) {
            return false;
        }
        const int value = body[i] - '0';
        sum += (i % 2 == 0) ? value : value * 3;
    }
    return sum % 10 == 0;
}

bool valid_utf8(const std::string& source) {
    std::size_t i = 0;
    while (i < source.size()) {
        const unsigned char lead = static_cast<unsigned char>(source[i]);
        if (lead <= 0x7f) {
            ++i;
            continue;
        }
        std::size_t extra = 0;
        unsigned char low = 0x80;
        unsigned char high = 0xbf;
        if (lead >= 0xc2 && lead <= 0xdf) {
            extra = 1;
        } else if (lead == 0xe0) {
            extra = 2;
            low = 0xa0;
        } else if (lead >= 0xe1 && lead <= 0xec) {
            extra = 2;
        } else if (lead == 0xed) {
            extra = 2;
            high = 0x9f;
        } else if (lead >= 0xee && lead <= 0xef) {
            extra = 2;
        } else if (lead == 0xf0) {
            extra = 3;
            low = 0x90;
        } else if (lead >= 0xf1 && lead <= 0xf3) {
            extra = 3;
        } else if (lead == 0xf4) {
            extra = 3;
            high = 0x8f;
        } else {
            return false;
        }
        if (i + extra >= source.size()) {
            return false;
        }
        for (std::size_t step = 1; step <= extra; ++step) {
            const unsigned char next =
                static_cast<unsigned char>(source[i + step]);
            const unsigned char min = step == 1 ? low : 0x80;
            const unsigned char max = step == 1 ? high : 0xbf;
            if (next < min || next > max) {
                return false;
            }
        }
        i += extra + 1;
    }
    return true;
}

value check(native_context& ctx, const value* args, const char* what,
            bool (*rule)(const std::string&)) {
    return make_int(rule(want_text(ctx, args[0], what)) ? 1 : 0);
}

value n_email(native_context& ctx, const value* args, std::size_t) {
    return check(ctx, args, "validate_email", valid_email);
}

value n_domain(native_context& ctx, const value* args, std::size_t) {
    return check(ctx, args, "validate_domain", valid_domain);
}

value n_ipv4(native_context& ctx, const value* args, std::size_t) {
    return check(ctx, args, "validate_ipv4",
                 [](const std::string& text) {
                     return parse_ipv4(text, nullptr);
                 });
}

value n_ipv6(native_context& ctx, const value* args, std::size_t) {
    return check(ctx, args, "validate_ipv6", parse_ipv6);
}

value n_mac(native_context& ctx, const value* args, std::size_t) {
    return check(ctx, args, "validate_mac", valid_mac);
}

value n_url(native_context& ctx, const value* args, std::size_t) {
    return check(ctx, args, "validate_url", valid_url);
}

value n_luhn(native_context& ctx, const value* args, std::size_t) {
    return check(ctx, args, "validate_luhn", valid_luhn);
}

value n_iban(native_context& ctx, const value* args, std::size_t) {
    return check(ctx, args, "validate_iban", valid_iban);
}

value n_isbn10(native_context& ctx, const value* args, std::size_t) {
    return check(ctx, args, "validate_isbn10", valid_isbn10);
}

value n_isbn13(native_context& ctx, const value* args, std::size_t) {
    return check(ctx, args, "validate_isbn13", valid_isbn13);
}

value n_utf8(native_context& ctx, const value* args, std::size_t) {
    return check(ctx, args, "validate_utf8", valid_utf8);
}

} // namespace

const native_entry validate_native_table[] = {
    {"validate_email", 1, n_email},
    {"validate_domain", 1, n_domain},
    {"validate_ipv4", 1, n_ipv4},
    {"validate_ipv6", 1, n_ipv6},
    {"validate_mac", 1, n_mac},
    {"validate_url", 1, n_url},
    {"validate_luhn", 1, n_luhn},
    {"validate_iban", 1, n_iban},
    {"validate_isbn10", 1, n_isbn10},
    {"validate_isbn13", 1, n_isbn13},
    {"validate_utf8", 1, n_utf8},
};

const std::size_t validate_native_count =
    sizeof(validate_native_table) / sizeof(validate_native_table[0]);

} // namespace virex
