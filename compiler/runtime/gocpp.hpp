// runtime support for c++ emitted by the go to c++ compiler.
//
// this header is included by every generated translation unit. it provides
// the pieces that are awkward to spell inline: go style printing, rune and
// byte conversions, checked integer operations, and panics. it is header only
// so a build needs no extra object files, only this include directory.
//
// the formatting functions follow go's fmt package closely enough for a
// byte for byte differential test. verbs outside the documented subset fall
// back to a visible marker rather than silently printing something wrong.

#pragma once

#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <sstream>
#include <string>
#include <type_traits>
#include <utility>

namespace gocpp {

// a panic writes one line to standard error and exits with status two, which
// is the status the go runtime uses. stack traces are not reproduced, so
// callers that compare stderr must treat that difference as expected.
[[noreturn]] inline void panic(const std::string& text) {
    std::cerr << "panic: " << text << '\n';
    std::cerr.flush();
    std::exit(2);
}

// marks the end of a function the checker proved terminating. it keeps the
// host compiler from warning about a path that cannot happen.
[[noreturn]] inline void unreachable() {
    std::abort();
}

inline std::int64_t len(const std::string& s) {
    return static_cast<std::int64_t>(s.size());
}

inline std::uint8_t byte_at(const std::string& s, std::int64_t i) {
    if (i < 0 || static_cast<std::uint64_t>(i) >= s.size()) {
        panic("index out of range");
    }
    return static_cast<std::uint8_t>(s[static_cast<std::size_t>(i)]);
}

// slices and arrays are checked through this shared helper so the message
// stays in one place when the collection runtime grows.
inline std::int64_t check_index(std::int64_t i, std::int64_t n) {
    if (i < 0 || i >= n) {
        panic("index out of range");
    }
    return i;
}

inline void check_slice_bounds(std::int64_t low, std::int64_t high,
                               std::int64_t max) {
    if (low < 0 || high < low || high > max) {
        panic("slice bounds out of range");
    }
}

// appends one code point as utf-8. invalid code points become the replacement
// character, which is what go does for string(rune) and for %c.
inline void append_rune(std::string& out, std::int64_t cp) {
    std::uint32_t c = static_cast<std::uint32_t>(cp);
    if (cp < 0 || cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff)) {
        c = 0xfffd;
    }
    if (c < 0x80) {
        out.push_back(static_cast<char>(c));
    } else if (c < 0x800) {
        out.push_back(static_cast<char>(0xc0 | (c >> 6)));
        out.push_back(static_cast<char>(0x80 | (c & 0x3f)));
    } else if (c < 0x10000) {
        out.push_back(static_cast<char>(0xe0 | (c >> 12)));
        out.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | (c & 0x3f)));
    } else {
        out.push_back(static_cast<char>(0xf0 | (c >> 18)));
        out.push_back(static_cast<char>(0x80 | ((c >> 12) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | (c & 0x3f)));
    }
}

inline std::string string_from_rune(std::int64_t cp) {
    std::string out;
    append_rune(out, cp);
    return out;
}

// decodes one rune from s at pos. returns the byte width, or zero when the
// bytes are not a valid encoding.
inline std::size_t decode_rune(const std::string& s, std::size_t pos,
                               std::int64_t& cp) {
    if (pos >= s.size()) {
        return 0;
    }
    const unsigned char b0 = static_cast<unsigned char>(s[pos]);
    if (b0 < 0x80) {
        cp = b0;
        return 1;
    }
    std::size_t need = 0;
    std::int64_t value = 0;
    if ((b0 & 0xe0) == 0xc0) {
        need = 1;
        value = b0 & 0x1f;
    } else if ((b0 & 0xf0) == 0xe0) {
        need = 2;
        value = b0 & 0x0f;
    } else if ((b0 & 0xf8) == 0xf0) {
        need = 3;
        value = b0 & 0x07;
    } else {
        return 0;
    }
    if (pos + need >= s.size()) {
        return 0;
    }
    for (std::size_t k = 1; k <= need; ++k) {
        const unsigned char b = static_cast<unsigned char>(s[pos + k]);
        if ((b & 0xc0) != 0x80) {
            return 0;
        }
        value = (value << 6) | (b & 0x3f);
    }
    cp = value;
    return need + 1;
}

inline std::string itoa(std::int64_t v) {
    char buf[32];
    const auto res = std::to_chars(buf, buf + sizeof(buf), v);
    return std::string(buf, res.ptr);
}

struct atoi_result {
    std::int64_t value;
    bool ok;
};

// mirrors strconv.Atoi: leading sign, decimal digits, no surrounding space,
// and an explicit ok flag instead of an error value until errors land in m4.
inline atoi_result atoi(const std::string& s) {
    if (s.empty()) {
        return {0, false};
    }
    std::size_t i = 0;
    bool neg = false;
    if (s[i] == '+' || s[i] == '-') {
        neg = s[i] == '-';
        i += 1;
        if (i == s.size()) {
            return {0, false};
        }
    }
    std::uint64_t value = 0;
    const std::uint64_t limit = neg
        ? static_cast<std::uint64_t>(INT64_MAX) + 1u
        : static_cast<std::uint64_t>(INT64_MAX);
    for (; i < s.size(); ++i) {
        const char c = s[i];
        if (c < '0' || c > '9') {
            return {0, false};
        }
        const std::uint64_t digit = static_cast<std::uint64_t>(c - '0');
        if (value > (limit - digit) / 10u) {
            return {0, false};
        }
        value = value * 10u + digit;
    }
    if (neg) {
        return {static_cast<std::int64_t>(0u - value), true};
    }
    return {static_cast<std::int64_t>(value), true};
}

inline std::string getenv(const std::string& key) {
    const char* value = std::getenv(key.c_str());
    return value != nullptr ? std::string(value) : std::string();
}

// checked integer division, because go panics while c++ traps with a signal
// that would not match the expected exit status. the minimum value divided by
// -1 wraps back to itself in go instead of overflowing.
inline std::int64_t idiv(std::int64_t a, std::int64_t b) {
    if (b == 0) {
        panic("integer divide by zero");
    }
    if (b == -1) {
        return static_cast<std::int64_t>(static_cast<std::uint64_t>(0)
                                         - static_cast<std::uint64_t>(a));
    }
    return a / b;
}

inline std::int64_t irem(std::int64_t a, std::int64_t b) {
    if (b == 0) {
        panic("integer divide by zero");
    }
    if (b == -1) {
        return 0;
    }
    return a % b;
}

// go defines shifts by large or negative counts. c++ makes both undefined.
template <typename T>
inline T shift_left(T v, std::int64_t n) {
    using U = typename std::make_unsigned<T>::type;
    if (n < 0) {
        panic("negative shift count");
    }
    if (static_cast<std::uint64_t>(n) >= sizeof(T) * 8u) {
        return 0;
    }
    return static_cast<T>(static_cast<U>(v) << n);
}

template <typename T>
inline T shift_right(T v, std::int64_t n) {
    if (n < 0) {
        panic("negative shift count");
    }
    if (static_cast<std::uint64_t>(n) >= sizeof(T) * 8u) {
        return v < 0 ? static_cast<T>(-1) : static_cast<T>(0);
    }
    return static_cast<T>(v >> n);
}

// go's shortest form uses the %g rule with the digit count as the exponent
// threshold. std::to_chars switches to exponent form one decimal place
// earlier (1e-04 instead of 0.0001), so the exponent case is re-rendered when
// go would have stayed in fixed notation.
inline std::string fixed_from_parts(std::string digits, std::int64_t dp,
                                    bool neg) {
    std::string out;
    if (neg) {
        out += '-';
    }
    if (dp <= 0) {
        out += "0.";
        out.append(static_cast<std::size_t>(-dp), '0');
        out += digits;
    } else if (dp >= static_cast<std::int64_t>(digits.size())) {
        out += digits;
        out.append(static_cast<std::size_t>(dp
                    - static_cast<std::int64_t>(digits.size())), '0');
    } else {
        out.append(digits, 0, static_cast<std::size_t>(dp));
        out += '.';
        out.append(digits, static_cast<std::size_t>(dp), std::string::npos);
    }
    return out;
}

// go's shortest form is the %g rule with the precision fixed at six digits
// for the exponent decision. std::to_chars uses a different threshold and may
// choose fixed where go chooses exponent or the reverse, so the digits are
// parsed once and re-rendered in go's style.
inline std::string normalize_exponent(const std::string& in) {
    std::string s = in;
    bool neg = false;
    if (!s.empty() && (s[0] == '-' || s[0] == '+')) {
        neg = s[0] == '-';
        s.erase(s.begin());
    }
    std::string digits;
    std::int64_t dp = 0;
    const std::size_t eat = s.find('e');
    if (eat == std::string::npos) {
        const std::size_t dot = s.find('.');
        const std::string whole = dot == std::string::npos ? s : s.substr(0, dot);
        const std::string frac =
            dot == std::string::npos ? std::string() : s.substr(dot + 1);
        digits = whole + frac;
        dp = static_cast<std::int64_t>(whole.size());
    } else {
        const std::string mantissa = s.substr(0, eat);
        std::string exponent = s.substr(eat + 1);
        bool exp_neg = false;
        if (!exponent.empty() && (exponent[0] == '+' || exponent[0] == '-')) {
            exp_neg = exponent[0] == '-';
            exponent.erase(exponent.begin());
        }
        std::int64_t exp = 0;
        for (const char c : exponent) {
            if (c >= '0' && c <= '9') {
                exp = exp * 10 + (c - '0');
            }
        }
        if (exp_neg) {
            exp = -exp;
        }
        const std::size_t dot = mantissa.find('.');
        const std::string whole =
            dot == std::string::npos ? mantissa : mantissa.substr(0, dot);
        const std::string frac =
            dot == std::string::npos ? std::string() : mantissa.substr(dot + 1);
        digits = whole + frac;
        dp = static_cast<std::int64_t>(whole.size()) + exp;
    }
    bool all_zero = true;
    for (const char c : digits) {
        if (c != '0') {
            all_zero = false;
            break;
        }
    }
    if (all_zero) {
        return neg ? "-0" : "0";
    }
    std::size_t lead = 0;
    while (lead < digits.size() && digits[lead] == '0') {
        lead += 1;
    }
    digits.erase(0, lead);
    dp -= static_cast<std::int64_t>(lead);
    while (digits.size() > 1 && digits.back() == '0') {
        digits.pop_back();
    }
    const std::int64_t exp = dp - 1;
    if (exp < -4 || exp >= 6) {
        std::string mantissa = digits.substr(0, 1);
        if (digits.size() > 1) {
            mantissa += '.';
            mantissa += digits.substr(1);
        }
        std::string exp_text = std::to_string(exp < 0 ? -exp : exp);
        while (exp_text.size() < 2) {
            exp_text.insert(exp_text.begin(), '0');
        }
        std::string out;
        if (neg) {
            out += '-';
        }
        out += mantissa;
        out += 'e';
        out += exp < 0 ? '-' : '+';
        out += exp_text;
        return out;
    }
    return fixed_from_parts(digits, dp, neg);
}

inline std::string format_shortest(double v) {
    if (std::isnan(v)) {
        return "NaN";
    }
    if (std::isinf(v)) {
        return v < 0 ? "-Inf" : "+Inf";
    }
    char buf[64];
    const auto res = std::to_chars(buf, buf + sizeof(buf), v);
    return normalize_exponent(std::string(buf, res.ptr));
}

inline std::string format_shortest(float v) {
    if (std::isnan(v)) {
        return "NaN";
    }
    if (std::isinf(v)) {
        return v < 0 ? "-Inf" : "+Inf";
    }
    char buf[64];
    const auto res = std::to_chars(buf, buf + sizeof(buf), v);
    return normalize_exponent(std::string(buf, res.ptr));
}

inline char hex_digit(unsigned v, bool upper) {
    if (v < 10) {
        return static_cast<char>('0' + v);
    }
    return static_cast<char>((upper ? 'A' : 'a') + (v - 10));
}

inline std::string quote_bytes(const std::string& s) {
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
            } else {
                out.append(s, i, width);
                i += width;
            }
        }
    }
    out += "\"";
    return out;
}

inline std::string quote_rune(std::int64_t cp) {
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
    } else if (cp >= 0 && cp < 0x20) {
        out += "\\x";
        out += hex_digit((static_cast<unsigned>(cp) >> 4) & 0xf, false);
        out += hex_digit(static_cast<unsigned>(cp) & 0xf, false);
    } else {
        append_rune(out, cp);
    }
    out += "'";
    return out;
}

// value writers shared by print, println, and the formatting verbs. the
// overload set is the only place that decides how a c++ type prints.
inline void write_value(std::ostream& out, const std::string& v) {
    out << v;
}

inline void write_value(std::ostream& out, const char* v) {
    out << (v != nullptr ? v : "");
}

inline void write_value(std::ostream& out, bool v) {
    out << (v ? "true" : "false");
}

template <typename T>
inline typename std::enable_if<std::is_integral<T>::value
                                   && !std::is_same<T, bool>::value,
                               void>::type
write_value(std::ostream& out, T v) {
    if (std::is_signed<T>::value) {
        out << static_cast<std::int64_t>(v);
    } else {
        out << static_cast<std::uint64_t>(v);
    }
}

inline void write_value(std::ostream& out, double v) {
    out << format_shortest(v);
}

inline void write_value(std::ostream& out, float v) {
    out << format_shortest(v);
}

inline bool is_string_operand(const std::string&) {
    return true;
}

inline bool is_string_operand(const char*) {
    return true;
}

template <std::size_t N>
inline bool is_string_operand(const char (&)[N]) {
    return true;
}

template <typename T>
inline bool is_string_operand(const T&) {
    return false;
}

// fmt.Print adds a space between two operands only when neither is a string.
inline void print_to(std::ostream&) {}

template <typename T>
inline void print_to(std::ostream& out, const T& v) {
    write_value(out, v);
}

template <typename T, typename U, typename... Rest>
inline void print_to(std::ostream& out, const T& v, const U& u,
                     const Rest&... rest) {
    write_value(out, v);
    if (!is_string_operand(v) && !is_string_operand(u)) {
        out << ' ';
    }
    print_to(out, u, rest...);
}

// fmt.Println separates every pair with one space.
inline void println_to(std::ostream&) {}

template <typename T>
inline void println_to(std::ostream& out, const T& v) {
    write_value(out, v);
}

template <typename T, typename... Rest>
inline void println_to(std::ostream& out, const T& v, const Rest&... rest) {
    write_value(out, v);
    if (sizeof...(rest) > 0) {
        out << ' ';
    }
    println_to(out, rest...);
}

template <typename... Args>
inline void print(const Args&... args) {
    print_to(std::cout, args...);
}

template <typename... Args>
inline void println(const Args&... args) {
    println_to(std::cout, args...);
    std::cout << '\n';
}

template <typename... Args>
inline void eprint(const Args&... args) {
    print_to(std::cerr, args...);
}

template <typename... Args>
inline void eprintln(const Args&... args) {
    println_to(std::cerr, args...);
    std::cerr << '\n';
}

template <typename... Args>
inline std::string sprint(const Args&... args) {
    std::ostringstream out;
    print_to(out, args...);
    return out.str();
}

template <typename... Args>
inline std::string sprintln(const Args&... args) {
    std::ostringstream out;
    println_to(out, args...);
    out << '\n';
    return out.str();
}

// padding follows printf: '-' pads on the right, '0' pads after a sign, and
// a precision on an integer turns the zero flag off.
inline std::string pad_field(const std::string& body, bool left, bool zero,
                             int width) {
    if (width <= static_cast<int>(body.size())) {
        return body;
    }
    const std::size_t count =
        static_cast<std::size_t>(width) - body.size();
    if (left) {
        return body + std::string(count, ' ');
    }
    if (!zero) {
        return std::string(count, ' ') + body;
    }
    if (!body.empty() && (body[0] == '-' || body[0] == '+')) {
        return body.substr(0, 1) + std::string(count, '0') + body.substr(1);
    }
    return std::string(count, '0') + body;
}

inline std::string unsigned_digits(std::uint64_t v, unsigned base,
                                   bool upper) {
    if (v == 0) {
        return "0";
    }
    std::string out;
    while (v > 0) {
        out.insert(out.begin(), hex_digit(static_cast<unsigned>(v % base),
                                          upper));
        v /= base;
    }
    return out;
}

inline std::string signed_digits(std::int64_t v, unsigned base, bool upper) {
    if (v < 0) {
        const std::uint64_t mag =
            static_cast<std::uint64_t>(-(v + 1)) + 1u;
        return "-" + unsigned_digits(mag, base, upper);
    }
    return unsigned_digits(static_cast<std::uint64_t>(v), base, upper);
}

struct format_spec {
    bool left = false;
    bool zero = false;
    bool plus = false;
    bool space = false;
    bool alt = false;
    int width = 0;
    int precision = -1;
    char verb = 'v';
};

inline std::string apply_int_format(const format_spec& spec,
                                    std::string digits,
                                    const std::string& prefix) {
    if (spec.precision >= 0
        && spec.precision > static_cast<int>(digits.size())) {
        const std::size_t fill =
            static_cast<std::size_t>(spec.precision) - digits.size();
        if (!digits.empty() && digits[0] == '-') {
            digits = "-" + std::string(fill, '0') + digits.substr(1);
        } else {
            digits = std::string(fill, '0') + digits;
        }
    }
    std::string body = prefix + digits;
    if (!digits.empty() && digits[0] == '-') {
        body = "-" + prefix + digits.substr(1);
    } else if (spec.plus) {
        body = "+" + prefix + digits;
    } else if (spec.space) {
        body = " " + prefix + digits;
    }
    return pad_field(body, spec.left, spec.zero && spec.precision < 0,
                     spec.width);
}

inline std::string format_integer(const format_spec& spec, std::int64_t v,
                                  bool upper) {
    switch (spec.verb) {
    case 'd':
        return apply_int_format(spec,
                                signed_digits(v, 10, false), "");
    case 'v':
        return apply_int_format(spec,
                                signed_digits(v, 10, false), "");
    case 'x':
        return apply_int_format(spec, signed_digits(v, 16, upper),
                                spec.alt ? "0x" : "");
    case 'X':
        return apply_int_format(spec, signed_digits(v, 16, true),
                                spec.alt ? "0X" : "");
    case 'o':
        return apply_int_format(spec, signed_digits(v, 8, false),
                                spec.alt ? "0" : "");
    case 'b':
        return apply_int_format(spec, signed_digits(v, 2, false),
                                spec.alt ? "0b" : "");
    case 'c':
        return pad_field(string_from_rune(v), spec.left, false, spec.width);
    case 'q':
        return pad_field(quote_rune(v), spec.left, false, spec.width);
    default:
        return std::string("%!") + spec.verb + "(int64=" + itoa(v) + ")";
    }
}

inline std::string format_string(const format_spec& spec,
                                 const std::string& v) {
    if (spec.verb == 'v' || spec.verb == 's') {
        std::string body = v;
        if (spec.precision >= 0
            && static_cast<std::size_t>(spec.precision) < body.size()) {
            body = body.substr(0, static_cast<std::size_t>(spec.precision));
        }
        return pad_field(body, spec.left, false, spec.width);
    }
    if (spec.verb == 'q') {
        return pad_field(quote_bytes(v), spec.left, false, spec.width);
    }
    if (spec.verb == 'x' || spec.verb == 'X') {
        const bool upper = spec.verb == 'X';
        std::string body;
        for (const char ch : v) {
            const unsigned c = static_cast<unsigned char>(ch);
            body += hex_digit((c >> 4) & 0xf, upper);
            body += hex_digit(c & 0xf, upper);
        }
        if (spec.space && !body.empty()) {
            body.insert(body.begin(), ' ');
        }
        return pad_field(body, spec.left, spec.zero, spec.width);
    }
    return std::string("%!") + spec.verb + "(string=" + v + ")";
}

inline std::string format_bool(const format_spec& spec, bool v) {
    if (spec.verb == 't' || spec.verb == 'v') {
        return pad_field(v ? "true" : "false", spec.left, false, spec.width);
    }
    return std::string("%!") + spec.verb + "(bool=" + (v ? "true" : "false")
        + ")";
}

inline std::string float_with_printf(const format_spec& spec, double v,
                                     char verb) {
    if (std::isnan(v)) {
        return pad_field("NaN", spec.left, false, spec.width);
    }
    if (std::isinf(v)) {
        return pad_field(v < 0 ? "-Inf" : "+Inf", spec.left, false,
                         spec.width);
    }
    std::string fmt = "%";
    if (spec.left) {
        fmt += '-';
    }
    if (spec.plus) {
        fmt += '+';
    }
    if (spec.space) {
        fmt += ' ';
    }
    if (spec.alt) {
        fmt += '#';
    }
    if (spec.zero) {
        fmt += '0';
    }
    if (spec.width > 0) {
        fmt += std::to_string(spec.width);
    }
    if (spec.precision >= 0) {
        fmt += '.';
        fmt += std::to_string(spec.precision);
    }
    fmt += verb;
    char buf[512];
    const int n = std::snprintf(buf, sizeof(buf), fmt.c_str(), v);
    if (n < 0) {
        return std::string("%!") + verb + "(float64)";
    }
    return std::string(buf, static_cast<std::size_t>(n));
}

inline std::string format_double(const format_spec& spec, double v,
                                 bool as_float) {
    if (spec.verb == 'v') {
        return pad_field(as_float ? format_shortest(static_cast<float>(v))
                                  : format_shortest(v),
                         spec.left, false, spec.width);
    }
    if (spec.verb == 'f' || spec.verb == 'F' || spec.verb == 'e'
        || spec.verb == 'E') {
        return float_with_printf(spec, v, spec.verb);
    }
    if (spec.verb == 'g' || spec.verb == 'G') {
        if (spec.precision < 0) {
            return pad_field(as_float ? format_shortest(static_cast<float>(v))
                                      : format_shortest(v),
                             spec.left, false, spec.width);
        }
        return float_with_printf(spec, v, spec.verb);
    }
    return std::string("%!") + spec.verb + "(float64=" + format_shortest(v)
        + ")";
}

// dispatch overloads keep the template below small. the float overload exists
// so that %v of a float32 keeps 32 bit shortest output instead of widening.
inline std::string format_value(const format_spec& spec, const std::string& v) {
    return format_string(spec, v);
}

inline std::string format_value(const format_spec& spec, const char* v) {
    return format_string(spec, v != nullptr ? std::string(v) : std::string());
}

inline std::string format_value(const format_spec& spec, bool v) {
    return format_bool(spec, v);
}

inline std::string format_value(const format_spec& spec, double v) {
    return format_double(spec, v, false);
}

inline std::string format_value(const format_spec& spec, float v) {
    return format_double(spec, static_cast<double>(v), true);
}

inline std::string format_unsigned_integer(const format_spec& spec,
                                           std::uint64_t v) {
    switch (spec.verb) {
    case 'd':
    case 'v':
        return apply_int_format(spec, unsigned_digits(v, 10, false), "");
    case 'x':
        return apply_int_format(spec, unsigned_digits(v, 16, false),
                                spec.alt ? "0x" : "");
    case 'X':
        return apply_int_format(spec, unsigned_digits(v, 16, true),
                                spec.alt ? "0X" : "");
    case 'o':
        return apply_int_format(spec, unsigned_digits(v, 8, false),
                                spec.alt ? "0" : "");
    case 'b':
        return apply_int_format(spec, unsigned_digits(v, 2, false),
                                spec.alt ? "0b" : "");
    case 'c':
        return pad_field(string_from_rune(static_cast<std::int64_t>(v)),
                         spec.left, false, spec.width);
    case 'q':
        return pad_field(quote_rune(static_cast<std::int64_t>(v)),
                         spec.left, false, spec.width);
    default:
        return std::string("%!") + spec.verb + "(uint64="
            + unsigned_digits(v, 10, false) + ")";
    }
}

template <typename T>
inline typename std::enable_if<std::is_integral<T>::value
                                   && !std::is_same<T, bool>::value,
                               std::string>::type
format_value(const format_spec& spec, T v) {
    if (std::is_signed<T>::value) {
        return format_integer(spec, static_cast<std::int64_t>(v),
                              spec.verb == 'X');
    }
    return format_unsigned_integer(spec, static_cast<std::uint64_t>(v));
}

// parses one verb starting after '%'. returns the index after the verb.
inline std::size_t parse_spec(const std::string& fmt, std::size_t at,
                              format_spec& spec) {
    const std::size_t n = fmt.size();
    while (at < n) {
        const char c = fmt[at];
        if (c == '-') {
            spec.left = true;
        } else if (c == '0') {
            spec.zero = true;
        } else if (c == '+') {
            spec.plus = true;
        } else if (c == ' ') {
            spec.space = true;
        } else if (c == '#') {
            spec.alt = true;
        } else {
            break;
        }
        at += 1;
    }
    while (at < n && fmt[at] >= '0' && fmt[at] <= '9') {
        spec.width = spec.width * 10 + (fmt[at] - '0');
        at += 1;
    }
    if (at < n && fmt[at] == '.') {
        at += 1;
        spec.precision = 0;
        while (at < n && fmt[at] >= '0' && fmt[at] <= '9') {
            spec.precision = spec.precision * 10 + (fmt[at] - '0');
            at += 1;
        }
    }
    if (at < n) {
        spec.verb = fmt[at];
        at += 1;
    }
    return at;
}

// formats the next operand against the next argument consuming verb and
// copies any literal text in between. a doubled percent does not consume an
// argument, so the scan keeps going.
template <typename T>
inline std::string format_next(const std::string& fmt, std::size_t& at,
                               const T& value) {
    std::string out;
    const std::size_t n = fmt.size();
    while (true) {
        const std::size_t p = fmt.find('%', at);
        if (p == std::string::npos) {
            out.append(fmt, at, std::string::npos);
            at = n;
            return out;
        }
        out.append(fmt, at, p - at);
        if (p + 1 < n && fmt[p + 1] == '%') {
            out += '%';
            at = p + 2;
            continue;
        }
        format_spec spec;
        at = parse_spec(fmt, p + 1, spec);
        out += format_value(spec, value);
        return out;
    }
}

inline void format_all(std::string&, const std::string&, std::size_t&) {}

template <typename T, typename... Rest>
inline void format_all(std::string& out, const std::string& fmt,
                       std::size_t& at, const T& value,
                       const Rest&... rest) {
    out += format_next(fmt, at, value);
    format_all(out, fmt, at, rest...);
}

template <typename... Args>
inline std::string sprintf(const std::string& fmt, const Args&... args) {
    std::string out;
    std::size_t at = 0;
    format_all(out, fmt, at, args...);
    if (at < fmt.size()) {
        out.append(fmt, at, std::string::npos);
    }
    return out;
}

template <typename... Args>
inline void printf(const std::string& fmt, const Args&... args) {
    std::cout << sprintf(fmt, args...);
}

// panic accepts any scalar that the printing layer understands. the string
// overload above is an exact match, so this only handles the other cases.
template <typename T>
[[noreturn]] inline void panic(const T& value) {
    panic(sprint(value));
}

// math wrappers keep generated code free of overload resolution surprises.
inline double math_abs(double v) { return std::fabs(v); }
inline double math_floor(double v) { return std::floor(v); }
inline double math_ceil(double v) { return std::ceil(v); }
inline double math_trunc(double v) { return std::trunc(v); }
inline double math_sqrt(double v) { return std::sqrt(v); }
inline double math_log(double v) { return std::log(v); }
inline double math_exp(double v) { return std::exp(v); }
inline double math_sin(double v) { return std::sin(v); }
inline double math_cos(double v) { return std::cos(v); }
inline double math_pow(double a, double b) { return std::pow(a, b); }
inline double math_mod(double a, double b) { return std::fmod(a, b); }
inline double math_hypot(double a, double b) { return std::hypot(a, b); }
inline double math_min(double a, double b) { return std::fmin(a, b); }
inline double math_max(double a, double b) { return std::fmax(a, b); }

// the min and max builtins take homogeneous arguments in the checked subset,
// so one template covers every numeric and string case. they compare with <
// and > rather than std::min so the emitted call reads like the source.
template <typename T>
inline T go_min(const T& a, const T& b) {
    return b < a ? b : a;
}

template <typename T>
inline T go_max(const T& a, const T& b) {
    return a < b ? b : a;
}

constexpr double math_pi = 3.14159265358979323846;
constexpr double math_e = 2.71828182845904523536;

} // namespace gocpp
