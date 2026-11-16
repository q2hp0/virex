#include "common/json_writer.h"

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <sstream>

namespace virex {

json_value json_value::make_object() {
    json_value v;
    v.kind_ = kind::object;
    return v;
}

json_value json_value::make_array() {
    json_value v;
    v.kind_ = kind::array;
    return v;
}

json_value json_value::make_string(const std::string& s) {
    json_value v;
    v.kind_ = kind::string;
    v.str_ = s;
    return v;
}

json_value json_value::make_number(double n) {
    json_value v;
    v.kind_ = kind::number;
    v.num_ = n;
    return v;
}

json_value json_value::make_bool(bool b) {
    json_value v;
    v.kind_ = kind::boolean;
    v.bool_ = b;
    return v;
}

json_value json_value::make_null() {
    json_value v;
    v.kind_ = kind::null_val;
    return v;
}

const json_value* json_value::find(const std::string& key) const {
    if (kind_ != kind::object) {
        return nullptr;
    }
    // later keys win, which is how most json readers settle duplicates
    const json_value* found = nullptr;
    for (const auto& field : fields_) {
        if (field.first == key) {
            found = &field.second;
        }
    }
    return found;
}

namespace {

void append_utf8(std::string& out, std::uint32_t code) {
    if (code <= 0x7f) {
        out.push_back(static_cast<char>(code));
    } else if (code <= 0x7ff) {
        out.push_back(static_cast<char>(0xc0 | (code >> 6)));
        out.push_back(static_cast<char>(0x80 | (code & 0x3f)));
    } else if (code <= 0xffff) {
        out.push_back(static_cast<char>(0xe0 | (code >> 12)));
        out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | (code & 0x3f)));
    } else {
        out.push_back(static_cast<char>(0xf0 | (code >> 18)));
        out.push_back(static_cast<char>(0x80 | ((code >> 12) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | (code & 0x3f)));
    }
}

struct json_parser {
    const std::string& text;
    std::size_t at = 0;
    std::string error;
    int depth = 0;

    bool fail(const std::string& what) {
        if (error.empty()) {
            error = what + " at byte " + std::to_string(at);
        }
        return false;
    }

    void skip_space() {
        while (at < text.size()) {
            const char c = text[at];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
                ++at;
            } else {
                break;
            }
        }
    }

    bool hex4(std::uint32_t& out) {
        if (at + 4 > text.size()) {
            return fail("short unicode escape");
        }
        out = 0;
        for (int i = 0; i < 4; ++i) {
            const char c = text[at++];
            out <<= 4;
            if (c >= '0' && c <= '9') {
                out |= static_cast<std::uint32_t>(c - '0');
            } else if (c >= 'a' && c <= 'f') {
                out |= static_cast<std::uint32_t>(c - 'a' + 10);
            } else if (c >= 'A' && c <= 'F') {
                out |= static_cast<std::uint32_t>(c - 'A' + 10);
            } else {
                return fail("bad unicode escape");
            }
        }
        return true;
    }

    bool string_body(std::string& out) {
        if (at >= text.size() || text[at] != '"') {
            return fail("expected string");
        }
        ++at;
        while (at < text.size()) {
            const unsigned char c = static_cast<unsigned char>(text[at++]);
            if (c == '"') {
                return true;
            }
            if (c < 0x20) {
                return fail("control character in string");
            }
            if (c != '\\') {
                out.push_back(static_cast<char>(c));
                continue;
            }
            if (at >= text.size()) {
                return fail("short escape");
            }
            const char esc = text[at++];
            switch (esc) {
            case '"': out.push_back('"'); break;
            case '\\': out.push_back('\\'); break;
            case '/': out.push_back('/'); break;
            case 'b': out.push_back('\b'); break;
            case 'f': out.push_back('\f'); break;
            case 'n': out.push_back('\n'); break;
            case 'r': out.push_back('\r'); break;
            case 't': out.push_back('\t'); break;
            case 'u': {
                std::uint32_t code = 0;
                if (!hex4(code)) {
                    return false;
                }
                if (code >= 0xd800 && code <= 0xdbff) {
                    if (at + 2 > text.size() || text[at] != '\\' ||
                        text[at + 1] != 'u') {
                        return fail("unpaired high surrogate");
                    }
                    at += 2;
                    std::uint32_t low = 0;
                    if (!hex4(low)) {
                        return false;
                    }
                    if (low < 0xdc00 || low > 0xdfff) {
                        return fail("bad low surrogate");
                    }
                    code = 0x10000 + ((code - 0xd800) << 10) + (low - 0xdc00);
                } else if (code >= 0xdc00 && code <= 0xdfff) {
                    return fail("unpaired low surrogate");
                }
                append_utf8(out, code);
                break;
            }
            default:
                return fail("unknown escape");
            }
        }
        return fail("unterminated string");
    }

    bool number(json_value& out) {
        const std::size_t start = at;
        if (at < text.size() && text[at] == '-') {
            ++at;
        }
        if (at >= text.size() || text[at] < '0' || text[at] > '9') {
            return fail("expected digit");
        }
        if (text[at] == '0') {
            ++at;
        } else {
            while (at < text.size() && text[at] >= '0' && text[at] <= '9') {
                ++at;
            }
        }
        if (at < text.size() && text[at] == '.') {
            ++at;
            if (at >= text.size() || text[at] < '0' || text[at] > '9') {
                return fail("expected fraction digit");
            }
            while (at < text.size() && text[at] >= '0' && text[at] <= '9') {
                ++at;
            }
        }
        if (at < text.size() && (text[at] == 'e' || text[at] == 'E')) {
            ++at;
            if (at < text.size() && (text[at] == '+' || text[at] == '-')) {
                ++at;
            }
            if (at >= text.size() || text[at] < '0' || text[at] > '9') {
                return fail("expected exponent digit");
            }
            while (at < text.size() && text[at] >= '0' && text[at] <= '9') {
                ++at;
            }
        }
        const std::string body = text.substr(start, at - start);
        char* stop = nullptr;
        const double value = std::strtod(body.c_str(), &stop);
        if (stop == nullptr || *stop != '\0' || !std::isfinite(value)) {
            return fail("number out of range");
        }
        out = json_value::make_number(value);
        return true;
    }

    bool value(json_value& out) {
        if (++depth > 128) {
            return fail("nesting is too deep");
        }
        skip_space();
        if (at >= text.size()) {
            --depth;
            return fail("expected value");
        }
        bool ok = false;
        const char c = text[at];
        if (c == '{') {
            ++at;
            out = json_value::make_object();
            skip_space();
            if (at < text.size() && text[at] == '}') {
                ++at;
                ok = true;
            } else {
                ok = true;
                while (ok) {
                    skip_space();
                    std::string key;
                    if (!string_body(key)) {
                        ok = false;
                        break;
                    }
                    skip_space();
                    if (at >= text.size() || text[at] != ':') {
                        ok = fail("expected colon");
                        break;
                    }
                    ++at;
                    json_value item;
                    if (!value(item)) {
                        ok = false;
                        break;
                    }
                    out.set(key, std::move(item));
                    skip_space();
                    if (at < text.size() && text[at] == ',') {
                        ++at;
                        continue;
                    }
                    if (at < text.size() && text[at] == '}') {
                        ++at;
                    } else {
                        ok = fail("expected comma or closing brace");
                    }
                    break;
                }
            }
        } else if (c == '[') {
            ++at;
            out = json_value::make_array();
            skip_space();
            if (at < text.size() && text[at] == ']') {
                ++at;
                ok = true;
            } else {
                ok = true;
                while (ok) {
                    json_value item;
                    if (!value(item)) {
                        ok = false;
                        break;
                    }
                    out.push(std::move(item));
                    skip_space();
                    if (at < text.size() && text[at] == ',') {
                        ++at;
                        continue;
                    }
                    if (at < text.size() && text[at] == ']') {
                        ++at;
                    } else {
                        ok = fail("expected comma or closing bracket");
                    }
                    break;
                }
            }
        } else if (c == '"') {
            std::string body;
            ok = string_body(body);
            if (ok) {
                out = json_value::make_string(body);
            }
        } else if (c == 't') {
            ok = text.compare(at, 4, "true") == 0;
            if (ok) {
                at += 4;
                out = json_value::make_bool(true);
            } else {
                ok = fail("expected true");
            }
        } else if (c == 'f') {
            ok = text.compare(at, 5, "false") == 0;
            if (ok) {
                at += 5;
                out = json_value::make_bool(false);
            } else {
                ok = fail("expected false");
            }
        } else if (c == 'n') {
            ok = text.compare(at, 4, "null") == 0;
            if (ok) {
                at += 4;
                out = json_value::make_null();
            } else {
                ok = fail("expected null");
            }
        } else if (c == '-' || (c >= '0' && c <= '9')) {
            ok = number(out);
        } else {
            ok = fail("unexpected character");
        }
        --depth;
        return ok;
    }
};

} // namespace

bool json_value::parse(const std::string& text, json_value& out,
                       std::string& error) {
    json_parser parser{text, 0, std::string(), 0};
    json_value result;
    if (!parser.value(result)) {
        error = parser.error.empty() ? "invalid json" : parser.error;
        return false;
    }
    parser.skip_space();
    if (parser.at != text.size()) {
        error = "trailing data at byte " + std::to_string(parser.at);
        return false;
    }
    out = std::move(result);
    error.clear();
    return true;
}

// duplicate keys are kept and written twice; whoever reads this can decide which one wins
void json_value::set(const std::string& key, json_value v) {
    fields_.emplace_back(key, std::move(v));
}

void json_value::push(json_value v) {
    items_.push_back(std::move(v));
}

// every character json forbids in a string is escaped, including the control
// range that a protocol reader would otherwise have to reject
static void write_escaped(std::ostream& out, const std::string& s) {
    static const char* hex = "0123456789abcdef";
    out << '"';
    for (unsigned char c : s) {
        switch (c) {
            case '"': out << "\\\""; break;
            case '\\': out << "\\\\"; break;
            case '\b': out << "\\b"; break;
            case '\f': out << "\\f"; break;
            case '\n': out << "\\n"; break;
            case '\r': out << "\\r"; break;
            case '\t': out << "\\t"; break;
            default:
                if (c < 0x20) {
                    out << "\\u00" << hex[(c >> 4) & 0xf] << hex[c & 0xf];
                } else {
                    out << static_cast<char>(c);
                }
                break;
        }
    }
    out << '"';
}

void json_value::dump_into(std::ostream& out, int indent, int depth) const {
    std::string pad(static_cast<std::size_t>(indent * (depth + 1)), ' ');
    std::string pad_close(static_cast<std::size_t>(indent * depth), ' ');

    switch (kind_) {
        case kind::object: {
            out << "{\n";
            for (std::size_t i = 0; i < fields_.size(); i++) {
                out << pad;
                write_escaped(out, fields_[i].first);
                out << ": ";
                fields_[i].second.dump_into(out, indent, depth + 1);
                if (i + 1 < fields_.size()) out << ",";
                out << "\n";
            }
            out << pad_close << "}";
            break;
        }
        case kind::array: {
            out << "[\n";
            for (std::size_t i = 0; i < items_.size(); i++) {
                out << pad;
                items_[i].dump_into(out, indent, depth + 1);
                if (i + 1 < items_.size()) out << ",";
                out << "\n";
            }
            out << pad_close << "]";
            break;
        }
        case kind::string:
            write_escaped(out, str_);
            break;
        case kind::number:
            if (!std::isfinite(num_)) {
                out << "null";
            } else if (num_ == std::floor(num_) && std::fabs(num_) < 1e15) {
                out << static_cast<long long>(num_);
            } else {
                // max_digits10 round trips the double and stays valid json
                out << std::setprecision(17) << num_;
            }
            break;
        case kind::boolean:
            out << (bool_ ? "true" : "false");
            break;
        case kind::null_val:
            out << "null";
            break;
    }
}

std::string json_value::dump(int indent) const {
    std::ostringstream ss;
    dump_into(ss, indent, 0);
    return ss.str();
}

}
