#ifndef GOCPP_STD_STRCONV_STRCONV_HPP
#define GOCPP_STD_STRCONV_STRCONV_HPP

namespace gocpp {

// strconv formatters used by generated code. go prints digits in lower case
// for bases above ten, which matches the table below.
inline std::string strconv_format_bool(bool value) {
    return value ? "true" : "false";
}

inline std::string strconv_format_int(std::int64_t value, std::int64_t base) {
    if (value == 0) {
        return "0";
    }
    if (base < 2 || base > 36) {
        panic("strconv: invalid base");
    }
    const char* digits = "0123456789abcdefghijklmnopqrstuvwxyz";
    std::uint64_t rest = value < 0
        ? static_cast<std::uint64_t>(-(value + 1)) + 1
        : static_cast<std::uint64_t>(value);
    std::string out;
    while (rest != 0) {
        out.insert(out.begin(), digits[rest % static_cast<std::uint64_t>(base)]);
        rest /= static_cast<std::uint64_t>(base);
    }
    if (value < 0) {
        out.insert(out.begin(), '-');
    }
    return out;
}

inline std::string strconv_format_uint(std::uint64_t value, std::int64_t base) {
    if (value == 0) {
        return "0";
    }
    if (base < 2 || base > 36) {
        panic("strconv: invalid base");
    }
    const char* digits = "0123456789abcdefghijklmnopqrstuvwxyz";
    std::string out;
    while (value != 0) {
        out.insert(out.begin(),
                   digits[value % static_cast<std::uint64_t>(base)]);
        value /= static_cast<std::uint64_t>(base);
    }
    return out;
}

// shared integer parser for strconv.ParseInt and ParseUint. base 0 infers the
// base from a prefix: 0x, 0b, 0o, or a bare leading zero for octal. underscores
// are accepted between digits only in that inferred mode, as go allows.
inline std::tuple<std::uint64_t, Error> strconv_parse_uint(
    const std::string& s, std::int64_t base, std::uint64_t limit,
    const std::string& fn) {
    const auto invalid = [&]() {
        return std::make_tuple(std::uint64_t{0}, new_error(
            fn + ": parsing " + quote_bytes(s) + ": invalid syntax"));
    };
    if (s.empty()) {
        return invalid();
    }
    std::int64_t radix = base;
    std::size_t i = 0;
    if (radix == 0) {
        if (s.size() >= 2 && s[0] == '0') {
            const char c = s[1];
            if (c == 'x' || c == 'X') {
                radix = 16;
                i = 2;
            } else if (c == 'b' || c == 'B') {
                radix = 2;
                i = 2;
            } else if (c == 'o' || c == 'O') {
                radix = 8;
                i = 2;
            } else {
                radix = 8;
                i = 1;
            }
        } else {
            radix = 10;
        }
    }
    if (radix < 2 || radix > 36) {
        return invalid();
    }
    std::uint64_t value = 0;
    bool any = false;
    bool overflow = false;
    bool underscore = false;
    while (i < s.size()) {
        const char c = s[i];
        if (c == '_') {
            if (base != 0 || !any || underscore) {
                return invalid();
            }
            underscore = true;
            i += 1;
            continue;
        }
        std::int64_t digit = 0;
        if (c >= '0' && c <= '9') {
            digit = c - '0';
        } else if (c >= 'a' && c <= 'z') {
            digit = c - 'a' + 10;
        } else if (c >= 'A' && c <= 'Z') {
            digit = c - 'A' + 10;
        } else {
            return invalid();
        }
        if (digit >= radix) {
            return invalid();
        }
        any = true;
        underscore = false;
        const std::uint64_t d = static_cast<std::uint64_t>(digit);
        if (!overflow) {
            if (value > (limit - d) / static_cast<std::uint64_t>(radix)) {
                overflow = true;
            } else {
                value = value * static_cast<std::uint64_t>(radix) + d;
            }
        }
        i += 1;
    }
    if (!any || underscore) {
        return invalid();
    }
    if (overflow) {
        return std::make_tuple(limit, new_error(
            fn + ": parsing " + quote_bytes(s) + ": value out of range"));
    }
    return std::make_tuple(value, Error{});
}

inline std::tuple<std::int64_t, Error> strconv_parse_int(
    const std::string& s, std::int64_t base, std::int64_t bit_size) {
    const auto invalid = [&]() {
        return std::make_tuple(std::int64_t{0}, new_error(
            "strconv.ParseInt: parsing " + quote_bytes(s) + ": invalid syntax"));
    };
    if (s.empty()) {
        return invalid();
    }
    bool neg = false;
    std::size_t start = 0;
    if (s[0] == '+' || s[0] == '-') {
        neg = s[0] == '-';
        start = 1;
    }
    if (start == s.size()) {
        return invalid();
    }
    std::int64_t bits = bit_size == 0 ? 64 : bit_size;
    if (bits != 8 && bits != 16 && bits != 32 && bits != 64) {
        return std::make_tuple(std::int64_t{0}, new_error(
            "strconv.ParseInt: invalid bit size " + strconv_format_int(bit_size, 10)));
    }
    const std::uint64_t positive =
        (std::uint64_t{1} << static_cast<unsigned>(bits - 1)) - 1u;
    const std::uint64_t limit = neg ? positive + 1u : positive;
    auto parsed = strconv_parse_uint(s.substr(start), base, limit,
                                     "strconv.ParseInt");
    if (!std::get<1>(parsed).is_nil()) {
        return std::make_tuple(std::int64_t{0}, std::get<1>(parsed));
    }
    const std::uint64_t magnitude = std::get<0>(parsed);
    if (neg) {
        if (magnitude == (std::uint64_t{1} << 63)) {
            return std::make_tuple(std::numeric_limits<std::int64_t>::min(),
                                   Error{});
        }
        return std::make_tuple(-static_cast<std::int64_t>(magnitude), Error{});
    }
    return std::make_tuple(static_cast<std::int64_t>(magnitude), Error{});
}

inline std::tuple<std::uint64_t, Error> strconv_parse_uint_call(
    const std::string& s, std::int64_t base, std::int64_t bit_size) {
    const auto invalid = [&]() {
        return std::make_tuple(std::uint64_t{0}, new_error(
            "strconv.ParseUint: parsing " + quote_bytes(s) + ": invalid syntax"));
    };
    if (s.empty()) {
        return invalid();
    }
    if (s[0] == '+' || s[0] == '-') {
        return invalid();
    }
    std::int64_t bits = bit_size == 0 ? 64 : bit_size;
    if (bits != 8 && bits != 16 && bits != 32 && bits != 64) {
        return std::make_tuple(std::uint64_t{0}, new_error(
            "strconv.ParseUint: invalid bit size " + strconv_format_int(bit_size, 10)));
    }
    const std::uint64_t limit =
        (std::uint64_t{1} << static_cast<unsigned>(bits)) - 1u;
    return strconv_parse_uint(s, base, limit, "strconv.ParseUint");
}

inline std::tuple<bool, Error> strconv_parse_bool(const std::string& s) {
    if (s == "1" || s == "t" || s == "T" || s == "true" || s == "TRUE"
        || s == "True") {
        return std::make_tuple(true, Error{});
    }
    if (s == "0" || s == "f" || s == "F" || s == "false" || s == "FALSE"
        || s == "False") {
        return std::make_tuple(false, Error{});
    }
    return std::make_tuple(false, new_error(
        "strconv.ParseBool: parsing " + quote_bytes(s) + ": invalid syntax"));
}

inline std::tuple<double, Error> strconv_parse_float(const std::string& s,
                                                     std::int64_t bit_size) {
    if (s.empty()) {
        return std::make_tuple(0.0, new_error(
            "strconv.ParseFloat: parsing " + quote_bytes(s)
            + ": invalid syntax"));
    }
    const char* begin = s.c_str();
    char* end = nullptr;
    errno = 0;
    const double value = std::strtod(begin, &end);
    if (end != begin + s.size()) {
        return std::make_tuple(0.0, new_error(
            "strconv.ParseFloat: parsing " + quote_bytes(s)
            + ": invalid syntax"));
    }
    if (errno == ERANGE) {
        // go reports overflow and underflow as ErrRange with the saturated
        // value, which flag turns into "value out of range".
        return std::make_tuple(value, new_error(
            "strconv.ParseFloat: parsing " + quote_bytes(s)
            + ": value out of range"));
    }
    if (bit_size == 32) {
        return std::make_tuple(static_cast<double>(static_cast<float>(value)),
                               Error{});
    }
    return std::make_tuple(value, Error{});
}

// --------------------------------------------------------- strconv extras

// the shortest decimal digits of a finite non-zero double, split into the
// significant digits and the decimal point position. 1.5 -> digits "15",
// dp 1; 0.00125 -> digits "125", dp -2.
struct StrconvFloatParts {
    std::string digits;
    std::int64_t dp = 0;
    bool neg = false;
};

template <typename F>
inline StrconvFloatParts strconv_float_parts_impl(F v) {
    StrconvFloatParts p;
    char buf[64];
    const auto res = std::to_chars(buf, buf + sizeof(buf), v);
    std::string s(buf, res.ptr);
    if (!s.empty() && s[0] == '-') {
        p.neg = true;
        s.erase(s.begin());
    }
    std::string mant = s;
    std::int64_t exp = 0;
    const std::size_t eat = s.find('e');
    if (eat != std::string::npos) {
        mant = s.substr(0, eat);
        std::string ex = s.substr(eat + 1);
        bool eneg = false;
        if (!ex.empty() && (ex[0] == '+' || ex[0] == '-')) {
            eneg = ex[0] == '-';
            ex.erase(ex.begin());
        }
        for (const char c : ex) {
            if (c >= '0' && c <= '9') {
                exp = exp * 10 + (c - '0');
            }
        }
        if (eneg) {
            exp = -exp;
        }
    }
    const std::size_t dot = mant.find('.');
    const std::string whole =
        dot == std::string::npos ? mant : mant.substr(0, dot);
    const std::string frac =
        dot == std::string::npos ? std::string() : mant.substr(dot + 1);
    p.digits = whole + frac;
    p.dp = static_cast<std::int64_t>(whole.size()) + exp;
    std::size_t lead = 0;
    while (lead < p.digits.size() && p.digits[lead] == '0') {
        lead += 1;
    }
    p.digits.erase(0, lead);
    p.dp -= static_cast<std::int64_t>(lead);
    while (p.digits.size() > 1 && p.digits.back() == '0') {
        p.digits.pop_back();
    }
    return p;
}

inline StrconvFloatParts strconv_float_parts(double v) {
    return strconv_float_parts_impl(v);
}

inline StrconvFloatParts strconv_float_parts(float v) {
    return strconv_float_parts_impl(v);
}

inline std::string strconv_exp_text(std::int64_t exp) {
    std::string out = exp < 0 ? "-" : "+";
    const std::uint64_t mag = exp < 0
        ? static_cast<std::uint64_t>(-(exp + 1)) + 1
        : static_cast<std::uint64_t>(exp);
    std::string digits = strconv_format_uint(mag, 10);
    if (digits.size() < 2) {
        digits.insert(digits.begin(), '0');
    }
    return out + digits;
}

template <typename F>
inline std::string strconv_shortest_typed(F v, char form) {
    if (v == static_cast<F>(0)) {
        const bool neg = std::signbit(v);
        if (form == 'f' || form == 'g' || form == 'G') {
            return neg ? "-0" : "0";
        }
        return std::string(neg ? "-0" : "0") + "e+00";
    }
    if (form == 'g' || form == 'G') {
        std::string out = format_shortest(v);
        if (form == 'G') {
            for (char& c : out) {
                if (c == 'e') {
                    c = 'E';
                }
            }
        }
        return out;
    }
    const StrconvFloatParts p = strconv_float_parts(v);
    if (form == 'f') {
        return fixed_from_parts(p.digits, p.dp, p.neg);
    }
    std::string out = p.neg ? "-" : "";
    out += p.digits.substr(0, 1);
    if (p.digits.size() > 1) {
        out += '.';
        out += p.digits.substr(1);
    }
    out += form == 'E' ? 'E' : 'e';
    out += strconv_exp_text(p.dp - 1);
    return out;
}

inline std::string strconv_float_prec(double v, char form, std::int64_t prec) {
    std::int64_t safe_prec = prec;
    if (safe_prec < 0) {
        safe_prec = 0;
    }
    // cap precision to keep formatting and allocation bounded.
    const std::int64_t cap = 1000000;
    if (safe_prec > cap) {
        safe_prec = cap;
    }
    const int width = static_cast<int>(safe_prec);
    std::vector<char> buf(static_cast<std::size_t>(width) + 400);
    for (;;) {
        int n = 0;
        if (form == 'f') {
            n = std::snprintf(buf.data(), buf.size(), "%.*f", width, v);
        } else if (form == 'e') {
            n = std::snprintf(buf.data(), buf.size(), "%.*e", width, v);
        } else if (form == 'E') {
            n = std::snprintf(buf.data(), buf.size(), "%.*E", width, v);
        } else if (form == 'g') {
            n = std::snprintf(buf.data(), buf.size(), "%.*g", width, v);
        } else {
            n = std::snprintf(buf.data(), buf.size(), "%.*G", width, v);
        }
        if (n < 0) {
            return "0";
        }
        if (static_cast<std::size_t>(n) < buf.size()) {
            return std::string(buf.data(), static_cast<std::size_t>(n));
        }
        buf.resize(static_cast<std::size_t>(n) + 1);
    }
}

inline std::string strconv_format_float(double v, std::int64_t fmt,
                                        std::int64_t prec,
                                        std::int64_t bit_size) {
    const char form = static_cast<char>(fmt);
    if (form != 'f' && form != 'e' && form != 'E' && form != 'g'
        && form != 'G') {
        panic(std::string("strconv: illegal AppendFloat/FormatFloat fmt"));
    }
    if (bit_size == 32) {
        const float narrowed = static_cast<float>(v);
        if (std::isnan(narrowed)) {
            return "NaN";
        }
        if (std::isinf(narrowed)) {
            return narrowed < 0 ? "-Inf" : "+Inf";
        }
        if (prec < 0) {
            return strconv_shortest_typed(narrowed, form);
        }
        return strconv_float_prec(static_cast<double>(narrowed), form, prec);
    }
    if (std::isnan(v)) {
        return "NaN";
    }
    if (std::isinf(v)) {
        return v < 0 ? "-Inf" : "+Inf";
    }
    if (prec < 0) {
        return strconv_shortest_typed(v, form);
    }
    return strconv_float_prec(v, form, prec);
}

// append_text grows a byte slice once and copies the text into it.
inline Slice<std::uint8_t> strconv_append_text(const Slice<std::uint8_t>& dst,
                                               const std::string& s) {
    Slice<std::uint8_t> out = dst;
    slice_grow(out, s.size());
    if (!s.empty()) {
        std::memcpy(out.buf->data() + out.off + out.len, s.data(), s.size());
    }
    out.len += s.size();
    return out;
}

inline Slice<std::uint8_t> strconv_append_int(const Slice<std::uint8_t>& dst,
                                              std::int64_t v,
                                              std::int64_t base) {
    return strconv_append_text(dst, strconv_format_int(v, base));
}

inline Slice<std::uint8_t> strconv_append_uint(const Slice<std::uint8_t>& dst,
                                               std::uint64_t v,
                                               std::int64_t base) {
    return strconv_append_text(dst, strconv_format_uint(v, base));
}

inline Slice<std::uint8_t> strconv_append_bool(const Slice<std::uint8_t>& dst,
                                               bool v) {
    return strconv_append_text(dst, strconv_format_bool(v));
}

inline Slice<std::uint8_t> strconv_append_float(const Slice<std::uint8_t>& dst,
                                                double v, std::int64_t fmt,
                                                std::int64_t prec,
                                                std::int64_t bit_size) {
    return strconv_append_text(dst,
                               strconv_format_float(v, fmt, prec, bit_size));
}

inline std::string quote_to_ascii(const std::string& s) {
    std::string out = "\"";
    std::size_t i = 0;
    while (i < s.size()) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c == '"') {
            out += "\\\"";
            i += 1;
        } else if (c == '\\') {
            out += "\\\\";
            i += 1;
        } else if (c == '\a') {
            out += "\\a";
            i += 1;
        } else if (c == '\b') {
            out += "\\b";
            i += 1;
        } else if (c == '\f') {
            out += "\\f";
            i += 1;
        } else if (c == '\n') {
            out += "\\n";
            i += 1;
        } else if (c == '\r') {
            out += "\\r";
            i += 1;
        } else if (c == '\t') {
            out += "\\t";
            i += 1;
        } else if (c == '\v') {
            out += "\\v";
            i += 1;
        } else if (c < 0x20 || c == 0x7f) {
            out += "\\x";
            out += hex_digit((c >> 4) & 0xf, false);
            out += hex_digit(c & 0xf, false);
            i += 1;
        } else if (c < 0x80) {
            out.push_back(static_cast<char>(c));
            i += 1;
        } else {
            std::int64_t cp = 0;
            const std::size_t width = decode_rune(s, i, cp);
            if (width == 0) {
                out += "\\x";
                out += hex_digit((c >> 4) & 0xf, false);
                out += hex_digit(c & 0xf, false);
                i += 1;
            } else if (cp < 0x10000) {
                out += "\\u";
                int shift = 12;
                while (shift >= 0) {
                    out += hex_digit(
                        (static_cast<unsigned>(cp) >> shift) & 0xf, false);
                    shift -= 4;
                }
                i += width;
            } else {
                out += "\\U";
                int shift = 28;
                while (shift >= 0) {
                    out += hex_digit(
                        (static_cast<unsigned>(cp) >> shift) & 0xf, false);
                    shift -= 4;
                }
                i += width;
            }
        }
    }
    out += "\"";
    return out;
}

inline std::string quote_rune_to_ascii(std::int64_t cp) {
    std::string out = "'";
    if (cp == '\'') {
        out += "\\'";
    } else if (cp == '\\') {
        out += "\\\\";
    } else if (cp == '\a') {
        out += "\\a";
    } else if (cp == '\b') {
        out += "\\b";
    } else if (cp == '\f') {
        out += "\\f";
    } else if (cp == '\n') {
        out += "\\n";
    } else if (cp == '\r') {
        out += "\\r";
    } else if (cp == '\t') {
        out += "\\t";
    } else if (cp == '\v') {
        out += "\\v";
    } else if (cp >= 0x20 && cp < 0x7f) {
        out.push_back(static_cast<char>(cp));
    } else if (cp >= 0 && (cp < 0x20 || cp == 0x7f)) {
        out += "\\x";
        out += hex_digit((static_cast<unsigned>(cp) >> 4) & 0xf, false);
        out += hex_digit(static_cast<unsigned>(cp) & 0xf, false);
    } else if (cp >= 0 && cp < 0x10000) {
        out += "\\u";
        int shift = 12;
        while (shift >= 0) {
            out += hex_digit((static_cast<unsigned>(cp) >> shift) & 0xf, false);
            shift -= 4;
        }
    } else {
        std::int64_t fixed = cp;
        if (fixed < 0 || fixed > 0x10ffff
            || (fixed >= 0xd800 && fixed <= 0xdfff)) {
            fixed = 0xfffd;
        }
        out += "\\U";
        int shift = 28;
        while (shift >= 0) {
            out += hex_digit((static_cast<unsigned>(fixed) >> shift) & 0xf,
                             false);
            shift -= 4;
        }
    }
    out += "'";
    return out;
}

// the printable tables live in gocpp.hpp so fmt %q can share them.
inline bool strconv_is_graphic(std::int64_t cp) {
    return is_graphic_rune(cp);
}

inline bool strconv_is_print(std::int64_t cp) {
    return is_print_rune(cp);
}

inline bool strconv_can_backquote(const std::string& s) {
    std::size_t i = 0;
    while (i < s.size()) {
        std::int64_t cp = 0;
        const std::size_t width = decode_rune(s, i, cp);
        if (width == 0) {
            return false;
        }
        if (width > 1) {
            if (cp == 0xfeff) {
                return false;
            }
            i += width;
            continue;
        }
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if ((c < ' ' && c != '\t') || c == '`' || c == 0x7f) {
            return false;
        }
        i += 1;
    }
    return true;
}

inline Error strconv_err_syntax() {
    return new_error(std::string("invalid syntax"));
}

inline int strconv_hex_value(char c) {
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

// unquote decodes a go string or rune literal. the result is a byte string;
// \x and octal escapes append their raw byte, while \u and \U encode utf-8,
// matching strconv.Unquote.
inline std::tuple<std::string, Error> strconv_unquote(const std::string& s) {
    if (s.size() < 2) {
        return std::make_tuple(std::string(), strconv_err_syntax());
    }
    const char quote = s[0];
    if (quote == '`') {
        if (s.back() != '`') {
            return std::make_tuple(std::string(), strconv_err_syntax());
        }
        const std::string body = s.substr(1, s.size() - 2);
        if (body.find('`') != std::string::npos) {
            return std::make_tuple(std::string(), strconv_err_syntax());
        }
        // carriage returns are discarded from raw strings, as the go spec
        // requires for raw string literals.
        std::string cleaned;
        cleaned.reserve(body.size());
        std::size_t k = 0;
        while (k < body.size()) {
            if (body[k] != '\r') {
                cleaned.push_back(body[k]);
            }
            k += 1;
        }
        return std::make_tuple(cleaned, Error{});
    }
    if (quote != '"' && quote != '\'') {
        return std::make_tuple(std::string(), strconv_err_syntax());
    }
    if (s.back() != quote) {
        return std::make_tuple(std::string(), strconv_err_syntax());
    }
    const std::string body = s.substr(1, s.size() - 2);
    if (body.find('\n') != std::string::npos) {
        return std::make_tuple(std::string(), strconv_err_syntax());
    }
    std::string out;
    std::size_t i = 0;
    bool any = false;
    while (i < body.size()) {
        if (body[i] != '\\') {
            std::int64_t cp = 0;
            const std::size_t width = decode_rune(body, i, cp);
            if (width == 0) {
                return std::make_tuple(std::string(), strconv_err_syntax());
            }
            out.append(body, i, width);
            i += width;
            any = true;
            if (quote == '\'' && i != body.size()) {
                return std::make_tuple(std::string(), strconv_err_syntax());
            }
            continue;
        }
        i += 1;
        if (i >= body.size()) {
            return std::make_tuple(std::string(), strconv_err_syntax());
        }
        const char esc = body[i];
        i += 1;
        if (esc == 'a') {
            out.push_back('\a');
        } else if (esc == 'b') {
            out.push_back('\b');
        } else if (esc == 'f') {
            out.push_back('\f');
        } else if (esc == 'n') {
            out.push_back('\n');
        } else if (esc == 'r') {
            out.push_back('\r');
        } else if (esc == 't') {
            out.push_back('\t');
        } else if (esc == 'v') {
            out.push_back('\v');
        } else if (esc == '\\' || esc == '"' || esc == '\'') {
            out.push_back(esc);
        } else if (esc >= '0' && esc <= '7') {
            if (i + 2 > body.size()) {
                return std::make_tuple(std::string(), strconv_err_syntax());
            }
            int value = esc - '0';
            int k = 0;
            while (k < 2) {
                const char c = body[i + static_cast<std::size_t>(k)];
                if (c < '0' || c > '7') {
                    return std::make_tuple(std::string(),
                                           strconv_err_syntax());
                }
                value = value * 8 + (c - '0');
                k += 1;
            }
            i += 2;
            if (value > 255) {
                return std::make_tuple(std::string(), strconv_err_syntax());
            }
            out.push_back(static_cast<char>(value));
        } else if (esc == 'x') {
            if (i + 2 > body.size()) {
                return std::make_tuple(std::string(), strconv_err_syntax());
            }
            const int hi = strconv_hex_value(body[i]);
            const int lo = strconv_hex_value(body[i + 1]);
            if (hi < 0 || lo < 0) {
                return std::make_tuple(std::string(), strconv_err_syntax());
            }
            i += 2;
            out.push_back(static_cast<char>((hi << 4) | lo));
        } else if (esc == 'u' || esc == 'U') {
            const int need = esc == 'u' ? 4 : 8;
            if (i + static_cast<std::size_t>(need) > body.size()) {
                return std::make_tuple(std::string(), strconv_err_syntax());
            }
            std::int64_t value = 0;
            int k = 0;
            while (k < need) {
                const int d = strconv_hex_value(body[i + static_cast<std::size_t>(k)]);
                if (d < 0) {
                    return std::make_tuple(std::string(),
                                           strconv_err_syntax());
                }
                value = value * 16 + d;
                k += 1;
            }
            i += static_cast<std::size_t>(need);
            if (value > 0x10ffff
                || (value >= 0xd800 && value <= 0xdfff)) {
                return std::make_tuple(std::string(), strconv_err_syntax());
            }
            append_rune(out, value);
        } else {
            return std::make_tuple(std::string(), strconv_err_syntax());
        }
        any = true;
        if (quote == '\'' && i != body.size()) {
            return std::make_tuple(std::string(), strconv_err_syntax());
        }
    }
    if (!any && quote != '"') {
        return std::make_tuple(std::string(), strconv_err_syntax());
    }
    return std::make_tuple(out, Error{});
}

inline std::tuple<std::string, Error> strconv_quoted_prefix(
    const std::string& s) {
    if (s.empty()) {
        return std::make_tuple(std::string(), strconv_err_syntax());
    }
    const char quote = s[0];
    if (quote == '`') {
        const std::size_t end = s.find('`', 1);
        if (end == std::string::npos) {
            return std::make_tuple(std::string(), strconv_err_syntax());
        }
        return std::make_tuple(s.substr(0, end + 1), Error{});
    }
    if (quote != '"' && quote != '\'') {
        return std::make_tuple(std::string(), strconv_err_syntax());
    }
    std::size_t i = 1;
    while (i < s.size()) {
        if (s[i] == '\\') {
            i += 2;
            continue;
        }
        if (s[i] == quote) {
            return std::make_tuple(s.substr(0, i + 1), Error{});
        }
        i += 1;
    }
    return std::make_tuple(std::string(), strconv_err_syntax());
}

inline Slice<std::uint8_t> strconv_append_quote(const Slice<std::uint8_t>& dst,
                                                const std::string& s) {
    return strconv_append_text(dst, quote_bytes(s));
}

inline Slice<std::uint8_t> strconv_append_quote_to_ascii(
    const Slice<std::uint8_t>& dst, const std::string& s) {
    return strconv_append_text(dst, quote_to_ascii(s));
}

inline Slice<std::uint8_t> strconv_append_quote_rune(
    const Slice<std::uint8_t>& dst, std::int64_t cp) {
    return strconv_append_text(dst, quote_rune(cp));
}

inline Slice<std::uint8_t> strconv_append_quote_rune_to_ascii(
    const Slice<std::uint8_t>& dst, std::int64_t cp) {
    return strconv_append_text(dst, quote_rune_to_ascii(cp));
}


} // namespace gocpp

#endif // GOCPP_STD_STRCONV_STRCONV_HPP
