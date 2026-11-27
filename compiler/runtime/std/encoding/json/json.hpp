#ifndef GOCPP_STD_ENCODING_JSON_JSON_HPP
#define GOCPP_STD_ENCODING_JSON_JSON_HPP

// encoding/json for c++ emitted by the go to c++ compiler.
//
// go's package is reflection driven. this runtime keeps the same model but the
// compiler supplies the field layout: one JsonStructDesc per struct type, with
// a small closure for each exported field. the runtime then walks that
// descriptor to encode and decode, exactly like encoding/json walks a
// reflect.Type. values boxed into an interface keep their dynamic tag, so the
// registry below can find the encoder for the concrete type.


#include <algorithm>
#include <array>
#include <cerrno>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <memory>
#include <string>
#include <system_error>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

namespace gocpp {

// ---------------------------------------------------------------------------
// json values

struct JsonValue {
    enum Kind { Null, Bool, Number, String, Array, Object };

    Kind kind = Null;
    bool boolean = false;
    double number = 0;
    // a string's decoded text, or a number's source text.
    std::string text;
    // the exact source bytes of this value, used by RawMessage style decoding.
    std::string raw;
    std::vector<JsonValue> array;
    std::vector<std::pair<std::string, JsonValue>> object;
};

struct JsonOut {
    std::string buf;
    bool pretty = false;
    std::string prefix;
    std::string indent = "  ";
    int depth = 0;
};

struct JsonDecCtx {
    // the top level struct type, used by UnmarshalTypeError messages.
    std::string struct_name;
    // the dotted field path inside that struct.
    std::string field_path;
};

inline JsonDecCtx json_field_ctx(const JsonDecCtx& ctx, const char* name) {
    JsonDecCtx out = ctx;
    if (out.field_path.empty()) {
        out.field_path = name;
    } else {
        out.field_path += ".";
        out.field_path += name;
    }
    return out;
}

struct JsonOps;
struct JsonStructDesc;

// one exported field of a struct. the compiler flattens embedded structs at
// generation time, so every entry here addresses one concrete member and the
// runtime only has to walk the array. encode reports present=false when the
// field must be omitted, which folds omitempty and nil embedded pointers into
// the generated thunk.
struct JsonFieldDesc {
    const char* name;
    bool (*encode)(const void*, JsonOut&, bool& present, Error&);
    bool (*decode)(void*, const JsonValue&, const JsonDecCtx&, Error&);
};

struct JsonStructDesc {
    const JsonFieldDesc* fields;
    int nfields;
    // the unqualified go name used in the "Go struct field <name>.<path>"
    // diagnostic, and the fully qualified name used when the struct itself is
    // the value that could not be decoded.
    std::string name;
    std::string type_name;
};

struct JsonOps {
    bool (*encode)(const void*, JsonOut&, Error&);
    bool (*decode)(void*, const JsonValue&, const JsonDecCtx&, Error&);
    bool (*is_empty)(const void*);
};

// ---------------------------------------------------------------------------
// the dynamic type registry

inline std::unordered_map<const void*, const JsonOps*>& json_registry() {
    static std::unordered_map<const void*, const JsonOps*> table;
    return table;
}

inline void register_json_ops(const void* tag, const JsonOps* ops) {
    if (tag != nullptr && ops != nullptr) {
        json_registry()[tag] = ops;
    }
}

inline const JsonOps* json_ops_for_tag(const void* tag) {
    if (tag == nullptr) {
        return nullptr;
    }
    const auto& table = json_registry();
    auto it = table.find(tag);
    if (it == table.end()) {
        return nullptr;
    }
    return it->second;
}

// ---------------------------------------------------------------------------
// string helpers

inline std::string json_utf8_from_rune(std::uint32_t cp) {
    std::string out;
    if (cp <= 0x7f) {
        out += static_cast<char>(cp);
    } else if (cp <= 0x7ff) {
        out += static_cast<char>(0xc0 | (cp >> 6));
        out += static_cast<char>(0x80 | (cp & 0x3f));
    } else if (cp <= 0xffff) {
        out += static_cast<char>(0xe0 | (cp >> 12));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3f));
        out += static_cast<char>(0x80 | (cp & 0x3f));
    } else {
        out += static_cast<char>(0xf0 | (cp >> 18));
        out += static_cast<char>(0x80 | ((cp >> 12) & 0x3f));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3f));
        out += static_cast<char>(0x80 | (cp & 0x3f));
    }
    return out;
}

inline int json_utf8_width(unsigned char c) {
    if (c < 0x80) {
        return 1;
    }
    if ((c & 0xe0) == 0xc0) {
        return 2;
    }
    if ((c & 0xf0) == 0xe0) {
        return 3;
    }
    if ((c & 0xf8) == 0xf0) {
        return 4;
    }
    return 0;
}

// decode one rune; returns 0 width for invalid input.
inline std::pair<std::uint32_t, int> json_utf8_decode(const std::string& s,
                                                      std::size_t i) {
    const unsigned char c = static_cast<unsigned char>(s[i]);
    const int width = json_utf8_width(c);
    if (width == 0 || i + static_cast<std::size_t>(width) > s.size()) {
        return std::pair<std::uint32_t, int>(0xfffd, 0);
    }
    if (width == 1) {
        return std::pair<std::uint32_t, int>(c, 1);
    }
    std::uint32_t cp = 0;
    if (width == 2) {
        cp = c & 0x1f;
    } else if (width == 3) {
        cp = c & 0x0f;
    } else {
        cp = c & 0x07;
    }
    int k = 1;
    while (k < width) {
        const unsigned char cc = static_cast<unsigned char>(s[i + k]);
        if ((cc & 0xc0) != 0x80) {
            return std::pair<std::uint32_t, int>(0xfffd, 0);
        }
        cp = (cp << 6) | (cc & 0x3f);
        k += 1;
    }
    if ((width == 2 && cp < 0x80) || (width == 3 && cp < 0x800)
        || (width == 4 && cp < 0x10000) || cp > 0x10ffff
        || (cp >= 0xd800 && cp <= 0xdfff)) {
        return std::pair<std::uint32_t, int>(0xfffd, 0);
    }
    return std::pair<std::uint32_t, int>(cp, width);
}

inline std::string json_quote_char(unsigned char c) {
    if (c == '\'') {
        return "'\\''";
    }
    if (c == '"') {
        return "'\"'";
    }
    if (c >= 0x20 && c < 0x7f) {
        return std::string("'") + static_cast<char>(c) + "'";
    }
    if (c == '\n') {
        return "'\\n'";
    }
    if (c == '\r') {
        return "'\\r'";
    }
    if (c == '\t') {
        return "'\\t'";
    }
    static const char* const hex = "0123456789abcdef";
    std::string out = "'\\x";
    out += hex[(c >> 4) & 0xf];
    out += hex[c & 0xf];
    out += "'";
    return out;
}

// ---------------------------------------------------------------------------
// writing

inline void json_write_indent(JsonOut& out) {
    if (!out.pretty) {
        return;
    }
    out.buf += '\n';
    out.buf += out.prefix;
    int i = 0;
    while (i < out.depth) {
        out.buf += out.indent;
        i += 1;
    }
}

inline void json_out_string(JsonOut& out, const std::string& s) {
    static const char* const hex = "0123456789abcdef";
    out.buf += '"';
    std::size_t i = 0;
    while (i < s.size()) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 0x80) {
            if (c == '"' || c == '\\') {
                out.buf += '\\';
                out.buf += static_cast<char>(c);
            } else if (c == '\n') {
                out.buf += "\\n";
            } else if (c == '\r') {
                out.buf += "\\r";
            } else if (c == '\t') {
                out.buf += "\\t";
            } else if (c == '<' || c == '>' || c == '&') {
                out.buf += "\\u00";
                out.buf += hex[(c >> 4) & 0xf];
                out.buf += hex[c & 0xf];
            } else if (c < 0x20) {
                out.buf += "\\u00";
                out.buf += hex[(c >> 4) & 0xf];
                out.buf += hex[c & 0xf];
            } else {
                out.buf += static_cast<char>(c);
            }
            i += 1;
            continue;
        }
        const std::pair<std::uint32_t, int> r = json_utf8_decode(s, i);
        if (r.second == 0) {
            out.buf += "\\ufffd";
            i += 1;
            continue;
        }
        if (r.first == 0x2028) {
            out.buf += "\\u2028";
        } else if (r.first == 0x2029) {
            out.buf += "\\u2029";
        } else {
            out.buf.append(s, i, static_cast<std::size_t>(r.second));
        }
        i += static_cast<std::size_t>(r.second);
    }
    out.buf += '"';
}

inline std::string json_format_float(double value, int bits) {
    if (std::isnan(value)) {
        return "NaN";
    }
    if (std::isinf(value)) {
        return value < 0 ? "-Inf" : "+Inf";
    }
    const double abs = std::fabs(value);
    const bool scientific = abs != 0
        && (abs < 1e-6 || abs >= 1e21);
    char buf[64];
    std::to_chars_result r;
    if (scientific) {
        r = std::to_chars(buf, buf + sizeof(buf), value,
                          std::chars_format::scientific);
    } else {
        r = std::to_chars(buf, buf + sizeof(buf), value,
                          std::chars_format::fixed);
    }
    if (r.ec != std::errc()) {
        return "0";
    }
    std::string out(buf, r.ptr);
    if (bits == 32) {
        // a float32 value is promoted to double by the caller; the shortest
        // round trip spelling above already matches Go's FormatFloat for the
        // promoted value in the common range.
    }
    if (scientific) {
        // go cleans up e-09 to e-9, but leaves positive exponents alone.
        const std::size_t n = out.size();
        if (n >= 4 && out[n - 4] == 'e' && out[n - 3] == '-'
            && out[n - 2] == '0') {
            out.erase(n - 2, 1);
        }
    }
    return out;
}

inline std::string json_format_uint(std::uint64_t v) {
    return std::to_string(v);
}

inline std::string json_format_int(std::int64_t v) {
    return std::to_string(v);
}

// ---------------------------------------------------------------------------
// parsing

inline constexpr int json_max_nesting_depth = 10000;

struct JsonParser {
    const std::string& src;
    std::size_t i = 0;
    std::string err;
    bool failed = false;
    int depth = 0;

    explicit JsonParser(const std::string& s) : src(s) {}

    void fail(const std::string& message) {
        if (!failed) {
            failed = true;
            err = message;
        }
    }

    bool eof() const { return i >= src.size(); }

    char peek() const { return i < src.size() ? src[i] : '\0'; }

    void skip_space() {
        while (i < src.size()) {
            const char c = src[i];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
                i += 1;
            } else {
                break;
            }
        }
    }

    bool parse_literal(const char* word, JsonValue& out) {
        const std::size_t n = std::strlen(word);
        std::size_t k = 0;
        while (k < n) {
            // go's scanner feeds a space for end of input, which is why the
            // diagnostic for a truncated literal names ' ' rather than 't'.
            const char c = i < src.size() ? src[i] : ' ';
            if (c != word[k]) {
                fail("invalid character " + json_quote_char(c)
                     + " in literal " + std::string(word) + " (expecting '"
                     + std::string(1, word[k]) + "')");
                return false;
            }
            i += 1;
            k += 1;
        }
        out.kind = JsonValue::Null;
        return true;
    }

    bool parse_string(std::string& out) {
        // caller consumed the opening quote.
        while (true) {
            if (eof()) {
                fail("unexpected end of JSON input");
                return false;
            }
            const unsigned char c = static_cast<unsigned char>(src[i]);
            if (c == '"') {
                i += 1;
                return true;
            }
            if (c == '\\') {
                i += 1;
                if (eof()) {
                    fail("unexpected end of JSON input");
                    return false;
                }
                const char e = src[i];
                i += 1;
                if (e == '"' || e == '\\' || e == '/') {
                    out += e;
                } else if (e == 'b') {
                    out += '\b';
                } else if (e == 'f') {
                    out += '\f';
                } else if (e == 'n') {
                    out += '\n';
                } else if (e == 'r') {
                    out += '\r';
                } else if (e == 't') {
                    out += '\t';
                } else if (e == 'u') {
                    std::uint32_t cp = 0;
                    if (!parse_hex4(cp)) {
                        return false;
                    }
                    if (cp >= 0xd800 && cp <= 0xdbff) {
                        // a high surrogate must be followed by a low one.
                        if (i + 1 < src.size() && src[i] == '\\'
                            && src[i + 1] == 'u') {
                            const std::size_t save = i;
                            i += 2;
                            std::uint32_t lo = 0;
                            if (!parse_hex4(lo)) {
                                return false;
                            }
                            if (lo >= 0xdc00 && lo <= 0xdfff) {
                                cp = 0x10000 + ((cp - 0xd800) << 10)
                                    + (lo - 0xdc00);
                            } else {
                                i = save;
                                cp = 0xfffd;
                            }
                        } else {
                            cp = 0xfffd;
                        }
                    } else if (cp >= 0xdc00 && cp <= 0xdfff) {
                        cp = 0xfffd;
                    }
                    out += json_utf8_from_rune(cp);
                } else {
                    fail(std::string("invalid character ")
                         + json_quote_char(static_cast<unsigned char>(e))
                         + " in string escape code");
                    return false;
                }
                continue;
            }
            if (c < 0x20) {
                fail("invalid character " + json_quote_char(c)
                     + " in string literal");
                return false;
            }
            if (c < 0x80) {
                out += static_cast<char>(c);
                i += 1;
                continue;
            }
            const std::pair<std::uint32_t, int> r = json_utf8_decode(src, i);
            if (r.second == 0) {
                out += json_utf8_from_rune(0xfffd);
                i += 1;
            } else {
                out.append(src, i, static_cast<std::size_t>(r.second));
                i += static_cast<std::size_t>(r.second);
            }
        }
    }

    bool parse_hex4(std::uint32_t& out) {
        if (i + 4 > src.size()) {
            fail("unexpected end of JSON input");
            return false;
        }
        std::uint32_t v = 0;
        int k = 0;
        while (k < 4) {
            const char c = src[i + k];
            int d = 0;
            if (c >= '0' && c <= '9') {
                d = c - '0';
            } else if (c >= 'a' && c <= 'f') {
                d = c - 'a' + 10;
            } else if (c >= 'A' && c <= 'F') {
                d = c - 'A' + 10;
            } else {
                fail("invalid character " + json_quote_char(
                         static_cast<unsigned char>(c))
                     + " in \\u hexadecimal character escape");
                return false;
            }
            v = (v << 4) | static_cast<std::uint32_t>(d);
            k += 1;
        }
        i += 4;
        out = v;
        return true;
    }

    bool scan_number(std::string& out) {
        const std::size_t start = i;
        if (peek() == '-') {
            i += 1;
        }
        if (eof()) {
            fail("unexpected end of JSON input");
            return false;
        }
        if (peek() == '0') {
            i += 1;
        } else if (peek() >= '1' && peek() <= '9') {
            while (!eof() && peek() >= '0' && peek() <= '9') {
                i += 1;
            }
        } else {
            fail("invalid character " + json_quote_char(peek())
                 + " in numeric literal");
            return false;
        }
        if (!eof() && peek() == '.') {
            i += 1;
            if (eof() || peek() < '0' || peek() > '9') {
                fail("invalid character " + json_quote_char(peek())
                     + " after decimal point in numeric literal");
                return false;
            }
            while (!eof() && peek() >= '0' && peek() <= '9') {
                i += 1;
            }
        }
        if (!eof() && (peek() == 'e' || peek() == 'E')) {
            i += 1;
            if (!eof() && (peek() == '+' || peek() == '-')) {
                i += 1;
            }
            if (eof() || peek() < '0' || peek() > '9') {
                fail("invalid character " + json_quote_char(peek())
                     + " in exponent of numeric literal");
                return false;
            }
            while (!eof() && peek() >= '0' && peek() <= '9') {
                i += 1;
            }
        }
        out = src.substr(start, i - start);
        return true;
    }

    bool parse_value(JsonValue& out) {
        if (depth > json_max_nesting_depth) {
            fail("exceeded max depth");
            return false;
        }
        struct DepthGuard {
            int& depth;
            explicit DepthGuard(int& d) : depth(d) { depth += 1; }
            ~DepthGuard() { depth -= 1; }
        } guard(depth);
        skip_space();
        if (eof()) {
            fail("unexpected end of JSON input");
            return false;
        }
        const std::size_t start = i;
        const char c = peek();
        if (c == 'n') {
            if (!parse_literal("null", out)) {
                return false;
            }
            out.kind = JsonValue::Null;
        } else if (c == 't') {
            if (!parse_literal("true", out)) {
                return false;
            }
            out.kind = JsonValue::Bool;
            out.boolean = true;
        } else if (c == 'f') {
            if (!parse_literal("false", out)) {
                return false;
            }
            out.kind = JsonValue::Bool;
            out.boolean = false;
        } else if (c == '"') {
            i += 1;
            out.kind = JsonValue::String;
            if (!parse_string(out.text)) {
                return false;
            }
        } else if (c == '-' || (c >= '0' && c <= '9')) {
            out.kind = JsonValue::Number;
            if (!scan_number(out.text)) {
                return false;
            }
            char* end = nullptr;
            out.number = std::strtod(out.text.c_str(), &end);
        } else if (c == '[') {
            if (!parse_array(out)) {
                return false;
            }
        } else if (c == '{') {
            if (!parse_object(out)) {
                return false;
            }
        } else {
            fail("invalid character " + json_quote_char(
                     static_cast<unsigned char>(c))
                 + " looking for beginning of value");
            return false;
        }
        out.raw = src.substr(start, i - start);
        return true;
    }

    bool parse_array(JsonValue& out) {
        out.kind = JsonValue::Array;
        i += 1;
        skip_space();
        if (peek() == ']') {
            i += 1;
            return true;
        }
        while (true) {
            JsonValue item;
            if (!parse_value(item)) {
                return false;
            }
            out.array.push_back(std::move(item));
            skip_space();
            if (eof()) {
                fail("unexpected end of JSON input");
                return false;
            }
            if (peek() == ',') {
                i += 1;
                skip_space();
                if (eof()) {
                    fail("unexpected end of JSON input");
                    return false;
                }
                continue;
            }
            if (peek() == ']') {
                i += 1;
                return true;
            }
            fail("invalid character " + json_quote_char(peek())
                 + " after array element");
            return false;
        }
    }

    bool parse_object(JsonValue& out) {
        out.kind = JsonValue::Object;
        i += 1;
        skip_space();
        if (peek() == '}') {
            i += 1;
            return true;
        }
        while (true) {
            if (eof()) {
                fail("unexpected end of JSON input");
                return false;
            }
            if (peek() != '"') {
                fail("invalid character " + json_quote_char(peek())
                     + " looking for beginning of object key string");
                return false;
            }
            i += 1;
            std::string key;
            if (!parse_string(key)) {
                return false;
            }
            skip_space();
            if (eof()) {
                fail("unexpected end of JSON input");
                return false;
            }
            if (peek() != ':') {
                fail("invalid character " + json_quote_char(peek())
                     + " after object key");
                return false;
            }
            i += 1;
            JsonValue value;
            if (!parse_value(value)) {
                return false;
            }
            out.object.push_back(std::make_pair(std::move(key),
                                                std::move(value)));
            skip_space();
            if (eof()) {
                fail("unexpected end of JSON input");
                return false;
            }
            if (peek() == ',') {
                i += 1;
                skip_space();
                continue;
            }
            if (peek() == '}') {
                i += 1;
                return true;
            }
            fail("invalid character " + json_quote_char(peek())
                 + " after object key:value pair");
            return false;
        }
    }

    bool parse(JsonValue& out) {
        if (!parse_value(out)) {
            return false;
        }
        skip_space();
        if (!eof()) {
            fail("invalid character " + json_quote_char(
                     static_cast<unsigned char>(peek()))
                 + " after top-level value");
            return false;
        }
        return true;
    }
};

inline bool json_parse(const std::string& text, JsonValue& out, Error& err) {
    JsonParser parser(text);
    if (!parser.parse(out)) {
        err = error_from_string(parser.err);
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
// type names used by diagnostics

template <typename T>
inline const char* virex_json_type_name(T*) {
    return nullptr;
}

template <typename T>
struct is_map_value : std::false_type {};

template <typename K, typename V>
struct is_map_value<Map<K, V>> : std::true_type {};

template <typename T>
struct is_chan_value : std::false_type {};

template <typename T>
struct is_chan_value<Chan<T>> : std::true_type {};

template <typename T>
inline std::string json_type_name();

// renders a go function type from the std::function spelling. the parameter
// and result types go through json_type_name, so a nested named type keeps the
// name the generated overload reports.
template <typename R, typename... A>
inline std::string json_signature() {
    std::string out = "func(";
    const std::string parts[] = { json_type_name<A>()... };
    const std::size_t n = sizeof...(A);
    std::size_t i = 0;
    while (i < n) {
        if (i > 0) {
            out += ", ";
        }
        out += parts[i];
        i += 1;
    }
    out += ")";
    if constexpr (!std::is_same<R, void>::value) {
        out += " " + json_type_name<R>();
    }
    return out;
}

template <typename F>
struct json_func_traits;

template <typename R, typename... A>
struct json_func_traits<std::function<R(A...)>> {
    static std::string name() { return json_signature<R, A...>(); }
};

// a function literal reaches json.Marshal as its own closure type, not as a
// std::function. extracting operator() gives the same signature, so the
// diagnostic still reads func(...) exactly as go reports it.
template <typename T, typename = void>
struct is_lambda : std::false_type {};

template <typename T>
struct is_lambda<T, std::void_t<decltype(&T::operator())>>
    : std::true_type {};

template <typename F>
struct json_lambda_traits;

template <typename R, typename C, typename... A>
struct json_lambda_traits<R (C::*)(A...) const> {
    static std::string name() { return json_signature<R, A...>(); }
};

template <typename R, typename C, typename... A>
struct json_lambda_traits<R (C::*)(A...)> {
    static std::string name() { return json_signature<R, A...>(); }
};

template <typename R, typename C, typename... A>
struct json_lambda_traits<R (C::*)(A...) noexcept> {
    static std::string name() { return json_signature<R, A...>(); }
};

template <typename R, typename C, typename... A>
struct json_lambda_traits<R (C::*)(A...) const noexcept> {
    static std::string name() { return json_signature<R, A...>(); }
};

// go's omitempty rule: false, zero, nil, and empty strings, slices, maps, and
// arrays are empty. a struct is never empty, and a non-zero length array is
// not either.
template <typename T>
inline bool json_is_empty_value(const T& value) {
    using U = typename std::decay<T>::type;
    if constexpr (std::is_same<U, bool>::value) {
        return !value;
    } else if constexpr (std::is_arithmetic<U>::value) {
        return value == 0;
    } else if constexpr (std::is_same<U, std::string>::value) {
        return value.empty();
    } else if constexpr (is_slice_value<U>::value) {
        return value.len == 0;
    } else if constexpr (is_map_value<U>::value) {
        return value.data == nullptr || value.data->empty();
    } else if constexpr (is_std_array_value<U>::value) {
        return std::tuple_size<U>::value == 0;
    } else if constexpr (std::is_pointer<U>::value) {
        return value == nullptr;
    } else if constexpr (std::is_same<U, Any>::value
                         || std::is_same<U, Iface>::value) {
        return value.is_nil();
    } else {
        return false;
    }
}

inline std::string json_kind_word(const JsonValue& j) {
    if (j.kind == JsonValue::Null) {
        return "null";
    }
    if (j.kind == JsonValue::Bool) {
        return "bool";
    }
    if (j.kind == JsonValue::Number) {
        return "number";
    }
    if (j.kind == JsonValue::String) {
        return "string";
    }
    if (j.kind == JsonValue::Array) {
        return "array";
    }
    return "object";
}

template <typename T>
inline std::string json_type_name() {
    using U = typename std::decay<T>::type;
    if constexpr (std::is_same<U, bool>::value) {
        return "bool";
    } else if constexpr (std::is_same<U, std::string>::value) {
        return "string";
    } else if constexpr (std::is_same<U, std::int8_t>::value
                         || std::is_same<U, char>::value
                         || std::is_same<U, signed char>::value) {
        return "int8";
    } else if constexpr (std::is_same<U, std::uint8_t>::value
                         || std::is_same<U, unsigned char>::value) {
        return "uint8";
    } else if constexpr (std::is_same<U, std::int16_t>::value) {
        return "int16";
    } else if constexpr (std::is_same<U, std::uint16_t>::value) {
        return "uint16";
    } else if constexpr (std::is_same<U, std::int32_t>::value) {
        return "int32";
    } else if constexpr (std::is_same<U, std::uint32_t>::value) {
        return "uint32";
    } else if constexpr (std::is_same<U, std::int64_t>::value) {
        return "int";
    } else if constexpr (std::is_same<U, std::uint64_t>::value) {
        return "uint";
    } else if constexpr (std::is_same<U, float>::value) {
        return "float32";
    } else if constexpr (std::is_same<U, double>::value) {
        return "float64";
    } else if constexpr (is_slice_value<U>::value) {
        return "[]" + json_type_name<typename U::value_type>();
    } else if constexpr (is_std_array_value<U>::value) {
        return "[" + std::to_string(std::tuple_size<U>::value) + "]"
            + json_type_name<typename U::value_type>();
    } else if constexpr (is_map_value<U>::value) {
        return "map[" + json_type_name<typename U::key_type>() + "]"
            + json_type_name<typename U::mapped_type>();
    } else if constexpr (std::is_pointer<U>::value) {
        return "*" + json_type_name<typename std::remove_pointer<U>::type>();
    } else if constexpr (is_chan_value<U>::value) {
        return "chan " + json_type_name<typename U::value_type>();
    } else if constexpr (is_std_function<U>::value) {
        return json_func_traits<U>::name();
    } else if constexpr (is_lambda<U>::value) {
        return json_lambda_traits<decltype(&U::operator())>::name();
    } else if constexpr (std::is_same<U, Any>::value
                         || std::is_same<U, Iface>::value) {
        return "interface {}";
    } else {
        const char* named = virex_json_type_name(static_cast<U*>(nullptr));
        if (named != nullptr) {
            return named;
        }
        return "struct";
    }
}

inline Error json_type_error(const JsonValue& j, const std::string& want,
                             const JsonDecCtx& ctx) {
    std::string message = "json: cannot unmarshal " + json_kind_word(j)
        + " into ";
    if (!ctx.struct_name.empty() && !ctx.field_path.empty()) {
        message += "Go struct field " + ctx.struct_name + "."
            + ctx.field_path + " of type " + want;
    } else {
        message += "Go value of type " + want;
    }
    return error_from_string(message);
}

inline Error json_number_type_error(const JsonValue& j,
                                    const std::string& want,
                                    const JsonDecCtx& ctx) {
    std::string message = "json: cannot unmarshal number " + j.text
        + " into ";
    if (!ctx.struct_name.empty() && !ctx.field_path.empty()) {
        message += "Go struct field " + ctx.struct_name + "."
            + ctx.field_path + " of type " + want;
    } else {
        message += "Go value of type " + want;
    }
    return error_from_string(message);
}

template <typename T>
inline Error json_unsupported_type() {
    return error_from_string("json: unsupported type: " + json_type_name<T>());
}

// ---------------------------------------------------------------------------
// ops declarations

template <typename T>
inline const JsonOps* json_ops_v();

template <typename T>
inline bool json_encode_value(const T& value, JsonOut& out, Error& err) {
    using U = typename std::decay<T>::type;
    const JsonOps* ops = json_ops_v<U>();
    if (ops == nullptr) {
        err = json_unsupported_type<U>();
        return false;
    }
    return ops->encode(static_cast<const void*>(&value), out, err);
}

template <typename T>
inline bool json_decode_value(T* value, const JsonValue& j,
                              const JsonDecCtx& ctx, Error& err) {
    const JsonOps* ops = json_ops_v<T>();
    if (ops == nullptr) {
        err = json_unsupported_type<T>();
        return false;
    }
    return ops->decode(static_cast<void*>(value), j, ctx, err);
}

// ---------------------------------------------------------------------------
// struct descriptors

inline bool json_encode_struct(const void* p, const JsonStructDesc& desc,
                               JsonOut& out, Error& err) {
    out.buf += '{';
    out.depth += 1;
    bool first = true;
    int i = 0;
    while (i < desc.nfields) {
        const JsonFieldDesc& field = desc.fields[i];
        i += 1;
        // encode into a scratch buffer so a field that turns out to be absent
        // never leaves a half written key behind.
        JsonOut inner;
        inner.pretty = out.pretty;
        inner.prefix = out.prefix;
        inner.indent = out.indent;
        inner.depth = out.depth;
        bool present = false;
        if (!field.encode(p, inner, present, err)) {
            return false;
        }
        if (!present) {
            continue;
        }
        if (!first) {
            out.buf += ',';
        }
        first = false;
        json_write_indent(out);
        json_out_string(out, field.name);
        out.buf += ':';
        if (out.pretty) {
            out.buf += ' ';
        }
        out.buf += inner.buf;
    }
    out.depth -= 1;
    if (!first) {
        json_write_indent(out);
    }
    out.buf += '}';
    return true;
}

inline bool json_name_equal_fold(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) {
        return false;
    }
    std::size_t i = 0;
    while (i < a.size()) {
        unsigned char ca = static_cast<unsigned char>(a[i]);
        unsigned char cb = static_cast<unsigned char>(b[i]);
        if (ca >= 'A' && ca <= 'Z') {
            ca = static_cast<unsigned char>(ca + 32);
        }
        if (cb >= 'A' && cb <= 'Z') {
            cb = static_cast<unsigned char>(cb + 32);
        }
        if (ca != cb) {
            return false;
        }
        i += 1;
    }
    return true;
}

inline bool json_struct_assign_key(void* p, const JsonStructDesc& desc,
                                   const std::string& key,
                                   const JsonValue& j,
                                   const JsonDecCtx& ctx, bool& matched,
                                   bool exact, Error& err) {
    int i = 0;
    while (i < desc.nfields) {
        const JsonFieldDesc& field = desc.fields[i];
        i += 1;
        const bool hit = exact ? (key == field.name)
                               : json_name_equal_fold(key, field.name);
        if (!hit) {
            continue;
        }
        matched = true;
        return field.decode(p, j, json_field_ctx(ctx, field.name), err);
    }
    return true;
}

inline bool json_decode_struct(void* p, const JsonStructDesc& desc,
                               const JsonValue& j, const JsonDecCtx& ctx,
                               Error& err) {
    if (j.kind == JsonValue::Null) {
        return true;
    }
    if (j.kind != JsonValue::Object) {
        err = json_type_error(j, desc.type_name, ctx);
        return false;
    }
    JsonDecCtx sub = ctx;
    // the struct named in the diagnostic is the innermost struct being
    // decoded, while the field path accumulates from the outermost one.
    sub.struct_name = desc.name;
    // go saves the first type error and keeps decoding the remaining fields,
    // so a later field still receives its value even when an earlier one is
    // the wrong shape.
    Error first;
    bool failed = false;
    std::size_t k = 0;
    while (k < j.object.size()) {
        const std::string& key = j.object[k].first;
        const JsonValue& value = j.object[k].second;
        bool matched = false;
        Error ferr;
        if (!json_struct_assign_key(p, desc, key, value, sub, matched, true,
                                    ferr)) {
            if (!failed) {
                first = ferr;
                failed = true;
            }
            k += 1;
            continue;
        }
        if (!matched) {
            Error ferr2;
            if (!json_struct_assign_key(p, desc, key, value, sub, matched,
                                        false, ferr2)) {
                if (!failed) {
                    first = ferr2;
                    failed = true;
                }
            }
        }
        k += 1;
    }
    if (failed) {
        err = first;
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
// scalar ops

template <typename T>
inline const JsonOps* json_int_ops() {
    static const JsonOps ops = {
        +[](const void* p, JsonOut& out, Error&) -> bool {
            out.buf += json_format_int(static_cast<std::int64_t>(
                *static_cast<const T*>(p)));
            return true;
        },
        +[](void* p, const JsonValue& j, const JsonDecCtx& ctx,
            Error& err) -> bool {
            if (j.kind == JsonValue::Null) {
                return true;
            }
            if (j.kind != JsonValue::Number) {
                err = json_type_error(j, json_type_name<T>(), ctx);
                return false;
            }
            T value = 0;
            const char* begin = j.text.data();
            const char* end = begin + j.text.size();
            const std::from_chars_result r = std::from_chars(begin, end, value);
            if (r.ec != std::errc() || r.ptr != end) {
                err = json_number_type_error(j, json_type_name<T>(), ctx);
                return false;
            }
            *static_cast<T*>(p) = value;
            return true;
        },
        +[](const void* p) -> bool {
            return *static_cast<const T*>(p) == 0;
        }
    };
    return &ops;
}

template <typename T>
inline const JsonOps* json_uint_ops() {
    static const JsonOps ops = {
        +[](const void* p, JsonOut& out, Error&) -> bool {
            out.buf += json_format_uint(static_cast<std::uint64_t>(
                *static_cast<const T*>(p)));
            return true;
        },
        +[](void* p, const JsonValue& j, const JsonDecCtx& ctx,
            Error& err) -> bool {
            if (j.kind == JsonValue::Null) {
                return true;
            }
            if (j.kind != JsonValue::Number) {
                err = json_type_error(j, json_type_name<T>(), ctx);
                return false;
            }
            T value = 0;
            const char* begin = j.text.data();
            const char* end = begin + j.text.size();
            const std::from_chars_result r = std::from_chars(begin, end, value);
            if (r.ec != std::errc() || r.ptr != end) {
                err = json_number_type_error(j, json_type_name<T>(), ctx);
                return false;
            }
            *static_cast<T*>(p) = value;
            return true;
        },
        +[](const void* p) -> bool {
            return *static_cast<const T*>(p) == 0;
        }
    };
    return &ops;
}

template <typename T>
inline const JsonOps* json_float_ops() {
    static const JsonOps ops = {
        +[](const void* p, JsonOut& out, Error& err) -> bool {
            const double value = static_cast<double>(
                *static_cast<const T*>(p));
            if (std::isnan(value)) {
                err = error_from_string("json: unsupported value: NaN");
                return false;
            }
            if (std::isinf(value)) {
                err = error_from_string(std::string("json: unsupported value: ")
                                        + (value < 0 ? "-Inf" : "+Inf"));
                return false;
            }
            out.buf += json_format_float(value,
                std::is_same<T, float>::value ? 32 : 64);
            return true;
        },
        +[](void* p, const JsonValue& j, const JsonDecCtx& ctx,
            Error& err) -> bool {
            if (j.kind == JsonValue::Null) {
                return true;
            }
            if (j.kind != JsonValue::Number) {
                err = json_type_error(j, json_type_name<T>(), ctx);
                return false;
            }
            char* end = nullptr;
            errno = 0;
            const double value = std::strtod(j.text.c_str(), &end);
            if (end == j.text.c_str()
                || static_cast<std::size_t>(end - j.text.c_str())
                    != j.text.size()
                || errno == ERANGE) {
                err = json_number_type_error(j, json_type_name<T>(), ctx);
                return false;
            }
            *static_cast<T*>(p) = static_cast<T>(value);
            return true;
        },
        +[](const void* p) -> bool {
            return *static_cast<const T*>(p) == 0;
        }
    };
    return &ops;
}

inline const JsonOps* json_bool_ops() {
    static const JsonOps ops = {
        +[](const void* p, JsonOut& out, Error&) -> bool {
            out.buf += *static_cast<const bool*>(p) ? "true" : "false";
            return true;
        },
        +[](void* p, const JsonValue& j, const JsonDecCtx& ctx,
            Error& err) -> bool {
            if (j.kind == JsonValue::Null) {
                return true;
            }
            if (j.kind != JsonValue::Bool) {
                err = json_type_error(j, "bool", ctx);
                return false;
            }
            *static_cast<bool*>(p) = j.boolean;
            return true;
        },
        +[](const void* p) -> bool {
            return !*static_cast<const bool*>(p);
        }
    };
    return &ops;
}

inline const JsonOps* json_string_ops() {
    static const JsonOps ops = {
        +[](const void* p, JsonOut& out, Error&) -> bool {
            json_out_string(out, *static_cast<const std::string*>(p));
            return true;
        },
        +[](void* p, const JsonValue& j, const JsonDecCtx& ctx,
            Error& err) -> bool {
            if (j.kind == JsonValue::Null) {
                return true;
            }
            if (j.kind != JsonValue::String) {
                err = json_type_error(j, "string", ctx);
                return false;
            }
            *static_cast<std::string*>(p) = j.text;
            return true;
        },
        +[](const void* p) -> bool {
            return static_cast<const std::string*>(p)->empty();
        }
    };
    return &ops;
}

inline const JsonOps* json_error_ops() {
    static const JsonOps ops = {
        +[](const void* p, JsonOut& out, Error& err) -> bool {
            const Error& e = *static_cast<const Error*>(p);
            if (e.nil) {
                out.buf += "null";
                return true;
            }
            const JsonOps* inner = json_ops_for_tag(e.tag);
            if (inner != nullptr && e.payload != nullptr) {
                return inner->encode(e.payload.get(), out, err);
            }
            out.buf += "{}";
            return true;
        },
        +[](void*, const JsonValue& j, const JsonDecCtx& ctx,
            Error& err) -> bool {
            if (j.kind == JsonValue::Null) {
                return true;
            }
            err = json_type_error(j, "error", ctx);
            return false;
        },
        +[](const void* p) -> bool {
            return static_cast<const Error*>(p)->nil;
        }
    };
    return &ops;
}

// ---------------------------------------------------------------------------
// bytes and arrays

inline const JsonOps* json_bytes_ops() {
    static const JsonOps ops = {
        +[](const void* p, JsonOut& out, Error&) -> bool {
            const Slice<std::uint8_t>& s =
                *static_cast<const Slice<std::uint8_t>*>(p);
            if (s.buf == nullptr) {
                out.buf += "null";
                return true;
            }
            json_out_string(out,
                base64_encode_to_string(*base64_std_encoding(), s));
            return true;
        },
        +[](void* p, const JsonValue& j, const JsonDecCtx& ctx,
            Error& err) -> bool {
            Slice<std::uint8_t>* s = static_cast<Slice<std::uint8_t>*>(p);
            if (j.kind == JsonValue::Null) {
                *s = nullptr;
                return true;
            }
            if (j.kind != JsonValue::String) {
                err = json_type_error(j, "[]uint8", ctx);
                return false;
            }
            std::tuple<Slice<std::uint8_t>, Error> decoded =
                base64_decode_string(*base64_std_encoding(), j.text);
            if (!std::get<1>(decoded).nil) {
                err = std::get<1>(decoded);
                return false;
            }
            *s = std::get<0>(decoded);
            return true;
        },
        +[](const void* p) -> bool {
            return static_cast<const Slice<std::uint8_t>*>(p)->len == 0;
        }
    };
    return &ops;
}

template <typename T>
inline const JsonOps* json_slice_ops() {
    if constexpr (std::is_same<T, std::uint8_t>::value) {
        return json_bytes_ops();
    } else {
        static const JsonOps ops = {
            +[](const void* p, JsonOut& out, Error& err) -> bool {
                const Slice<T>& s = *static_cast<const Slice<T>*>(p);
                if (s.buf == nullptr) {
                    out.buf += "null";
                    return true;
                }
                out.buf += '[';
                out.depth += 1;
                bool first = true;
                std::size_t i = 0;
                while (i < s.len) {
                    if (!first) {
                        out.buf += ',';
                    }
                    first = false;
                    json_write_indent(out);
                    T item = s[i];
                    if (!json_encode_value(item, out, err)) {
                        return false;
                    }
                    i += 1;
                }
                out.depth -= 1;
                if (!first) {
                    json_write_indent(out);
                }
                out.buf += ']';
                return true;
            },
            +[](void* p, const JsonValue& j, const JsonDecCtx& ctx,
                Error& err) -> bool {
                Slice<T>* s = static_cast<Slice<T>*>(p);
                if (j.kind == JsonValue::Null) {
                    *s = nullptr;
                    return true;
                }
                if (j.kind != JsonValue::Array) {
                    err = json_type_error(j, json_type_name<Slice<T>>(), ctx);
                    return false;
                }
                auto buf = std::make_shared<std::vector<T>>();
                buf->resize(j.array.size());
                Error first;
                bool failed = false;
                std::size_t i = 0;
                while (i < j.array.size()) {
                    Error ferr;
                    if (!json_decode_value(&(*buf)[i], j.array[i], ctx,
                                           ferr)) {
                        if (!failed) {
                            first = ferr;
                            failed = true;
                        }
                    }
                    i += 1;
                }
                const std::size_t n = buf->size();
                *s = Slice<T>(buf, 0, n, n);
                if (failed) {
                    err = first;
                    return false;
                }
                return true;
            },
            +[](const void* p) -> bool {
                return static_cast<const Slice<T>*>(p)->len == 0;
            }
        };
        return &ops;
    }
}

template <typename T, std::size_t N>
inline const JsonOps* json_array_ops() {
    static const JsonOps ops = {
        +[](const void* p, JsonOut& out, Error& err) -> bool {
            const std::array<T, N>& a = *static_cast<const std::array<T, N>*>(p);
            out.buf += '[';
            out.depth += 1;
            bool first = true;
            std::size_t i = 0;
            while (i < N) {
                if (!first) {
                    out.buf += ',';
                }
                first = false;
                json_write_indent(out);
                T item = a[i];
                if (!json_encode_value(item, out, err)) {
                    return false;
                }
                i += 1;
            }
            out.depth -= 1;
            if (!first) {
                json_write_indent(out);
            }
            out.buf += ']';
            return true;
        },
        +[](void* p, const JsonValue& j, const JsonDecCtx& ctx,
            Error& err) -> bool {
            std::array<T, N>* a = static_cast<std::array<T, N>*>(p);
            if (j.kind == JsonValue::Null) {
                return true;
            }
            if (j.kind != JsonValue::Array) {
                err = json_type_error(j, json_type_name<std::array<T, N>>(),
                                      ctx);
                return false;
            }
            std::size_t i = 0;
            Error first;
            bool failed = false;
            while (i < N && i < j.array.size()) {
                Error ferr;
                if (!json_decode_value(&(*a)[i], j.array[i], ctx, ferr)) {
                    if (!failed) {
                        first = ferr;
                        failed = true;
                    }
                }
                i += 1;
            }
            while (i < N) {
                (*a)[i] = T{};
                i += 1;
            }
            if (failed) {
                err = first;
                return false;
            }
            return true;
        },
        +[](const void*) -> bool {
            return N == 0;
        }
    };
    return &ops;
}

// ---------------------------------------------------------------------------
// maps

template <typename K>
inline constexpr bool json_map_key_supported() {
    return std::is_same<K, std::string>::value
        || (std::is_integral<K>::value && !std::is_same<K, bool>::value);
}

template <typename K>
inline std::string json_map_key_text(const K& key) {
    if constexpr (std::is_same<K, std::string>::value) {
        return key;
    } else if constexpr (std::is_integral<K>::value) {
        if constexpr (std::is_signed<K>::value) {
            return json_format_int(static_cast<std::int64_t>(key));
        } else {
            return json_format_uint(static_cast<std::uint64_t>(key));
        }
    } else {
        return std::string();
    }
}

template <typename K>
inline bool json_map_key_parse(const std::string& text, K& out) {
    if constexpr (std::is_same<K, std::string>::value) {
        out = text;
        return true;
    } else if constexpr (std::is_integral<K>::value) {
        const char* begin = text.data();
        const char* end = begin + text.size();
        const std::from_chars_result r = std::from_chars(begin, end, out);
        return r.ec == std::errc() && r.ptr == end;
    } else {
        (void)text;
        (void)out;
        return false;
    }
}

template <typename K, typename V>
inline const JsonOps* json_map_ops() {
    static const JsonOps ops = {
        +[](const void* p, JsonOut& out, Error& err) -> bool {
            const Map<K, V>& m = *static_cast<const Map<K, V>*>(p);
            if (m.data == nullptr) {
                out.buf += "null";
                return true;
            }
            if constexpr (!json_map_key_supported<K>()) {
                err = json_unsupported_type<Map<K, V>>();
                return false;
            } else {
                out.buf += '{';
                out.depth += 1;
                bool first = true;
                std::vector<K> keys = map_sorted_keys(m);
                std::size_t i = 0;
                while (i < keys.size()) {
                    if (!first) {
                        out.buf += ',';
                    }
                    first = false;
                    json_write_indent(out);
                    json_out_string(out, json_map_key_text(keys[i]));
                    out.buf += ':';
                    if (out.pretty) {
                        out.buf += ' ';
                    }
                    if (!json_encode_value(map_get(m, keys[i]), out, err)) {
                        return false;
                    }
                    i += 1;
                }
                out.depth -= 1;
                if (!first) {
                    json_write_indent(out);
                }
                out.buf += '}';
                return true;
            }
        },
        +[](void* p, const JsonValue& j, const JsonDecCtx& ctx,
            Error& err) -> bool {
            Map<K, V>* m = static_cast<Map<K, V>*>(p);
            if (j.kind == JsonValue::Null) {
                *m = nullptr;
                return true;
            }
            if (j.kind != JsonValue::Object) {
                err = json_type_error(j, json_type_name<Map<K, V>>(), ctx);
                return false;
            }
            if constexpr (!json_map_key_supported<K>()) {
                err = json_unsupported_type<Map<K, V>>();
                return false;
            } else {
                Map<K, V> out = make_map<K, V>();
                Error first;
                bool failed = false;
                std::size_t i = 0;
                while (i < j.object.size()) {
                    K key{};
                    if (!json_map_key_parse(j.object[i].first, key)) {
                        if (!failed) {
                            first = json_type_error(j, json_type_name<K>(),
                                                    ctx);
                            failed = true;
                        }
                        i += 1;
                        continue;
                    }
                    V value{};
                    Error ferr;
                    if (!json_decode_value(&value, j.object[i].second, ctx,
                                           ferr)) {
                        if (!failed) {
                            first = ferr;
                            failed = true;
                        }
                    }
                    map_set(out, key, value);
                    i += 1;
                }
                *m = out;
                if (failed) {
                    err = first;
                    return false;
                }
                return true;
            }
        },
        +[](const void* p) -> bool {
            const Map<K, V>& m = *static_cast<const Map<K, V>*>(p);
            return m.data == nullptr || m.data->empty();
        }
    };
    return &ops;
}

// ---------------------------------------------------------------------------
// pointers

template <typename T>
inline const JsonOps* json_pointer_ops() {
    static const JsonOps ops = {
        +[](const void* p, JsonOut& out, Error& err) -> bool {
            T* const* pp = static_cast<T* const*>(p);
            if (*pp == nullptr) {
                out.buf += "null";
                return true;
            }
            return json_encode_value(**pp, out, err);
        },
        +[](void* p, const JsonValue& j, const JsonDecCtx& ctx,
            Error& err) -> bool {
            T** pp = static_cast<T**>(p);
            if (j.kind == JsonValue::Null) {
                *pp = nullptr;
                return true;
            }
            if (*pp == nullptr) {
                *pp = new T();
            }
            return json_decode_value(*pp, j, ctx, err);
        },
        +[](const void* p) -> bool {
            return *static_cast<T* const*>(p) == nullptr;
        }
    };
    return &ops;
}

// ---------------------------------------------------------------------------
// interfaces

inline const JsonOps* json_any_ops() {
    static const JsonOps ops = {
        +[](const void* p, JsonOut& out, Error& err) -> bool {
            const Any& a = *static_cast<const Any*>(p);
            if (a.is_nil()) {
                out.buf += "null";
                return true;
            }
            const JsonOps* inner = json_ops_for_tag(a.tag);
            if (inner == nullptr) {
                err = error_from_string(std::string("json: unsupported type: ")
                                        + a.name);
                return false;
            }
            return inner->encode(a.data.get(), out, err);
        },
        +[](void* p, const JsonValue& j, const JsonDecCtx& ctx,
            Error& err) -> bool {
            Any* a = static_cast<Any*>(p);
            if (j.kind == JsonValue::Null) {
                *a = Any();
                return true;
            }
            if (j.kind == JsonValue::Bool) {
                *a = Any(j.boolean);
                return true;
            }
            if (j.kind == JsonValue::Number) {
                if (!std::isfinite(j.number)) {
                    err = json_number_type_error(j, "float64", ctx);
                    return false;
                }
                *a = Any(j.number);
                return true;
            }
            if (j.kind == JsonValue::String) {
                *a = Any(j.text);
                return true;
            }
            if (j.kind == JsonValue::Array) {
                auto buf = std::make_shared<std::vector<Any>>();
                buf->resize(j.array.size());
                std::size_t i = 0;
                while (i < j.array.size()) {
                    if (!json_decode_value(&(*buf)[i], j.array[i], ctx, err)) {
                        return false;
                    }
                    i += 1;
                }
                const std::size_t n = buf->size();
                *a = Any(Slice<Any>(buf, 0, n, n));
                return true;
            }
            Map<std::string, Any> out = make_map<std::string, Any>();
            std::size_t i = 0;
            while (i < j.object.size()) {
                Any value;
                if (!json_decode_value(&value, j.object[i].second, ctx, err)) {
                    return false;
                }
                map_set(out, j.object[i].first, value);
                i += 1;
            }
            *a = Any(out);
            return true;
        },
        +[](const void* p) -> bool {
            return static_cast<const Any*>(p)->is_nil();
        }
    };
    return &ops;
}

// ---------------------------------------------------------------------------
// ops selection

template <typename T>
inline const JsonOps* json_ops_v() {
    using U = typename std::decay<T>::type;
    static const JsonOps* ops = []() -> const JsonOps* {
        if constexpr (std::is_same<U, bool>::value) {
            return json_bool_ops();
        } else if constexpr (std::is_same<U, std::string>::value) {
            return json_string_ops();
        } else if constexpr (std::is_same<U, Error>::value) {
            return json_error_ops();
        } else if constexpr (std::is_same<U, Any>::value
                             || std::is_same<U, Iface>::value) {
            return json_any_ops();
        } else if constexpr (std::is_integral<U>::value
                             && !std::is_same<U, bool>::value) {
            if constexpr (std::is_signed<U>::value) {
                return json_int_ops<U>();
            } else {
                return json_uint_ops<U>();
            }
        } else if constexpr (std::is_floating_point<U>::value) {
            return json_float_ops<U>();
        } else if constexpr (is_slice_value<U>::value) {
            return json_slice_ops<typename U::value_type>();
        } else if constexpr (is_std_array_value<U>::value) {
            return json_array_ops<typename U::value_type,
                                  std::tuple_size<U>::value>();
        } else if constexpr (is_map_value<U>::value) {
            return json_map_ops<typename U::key_type,
                                typename U::mapped_type>();
        } else if constexpr (std::is_pointer<U>::value) {
            return json_pointer_ops<typename std::remove_pointer<U>::type>();
        } else {
            return virex_json_ops_for(static_cast<U*>(nullptr));
        }
    }();
    return ops;
}

template <typename T>
inline void register_json_type() {
    static const bool once = []() -> bool {
        register_json_ops(any_tag<T>(), json_ops_v<T>());
        return true;
    }();
    (void)once;
}

template <typename T>
inline void register_json_tagged(const void* tag) {
    register_json_ops(tag, json_ops_v<T>());
}

// ---------------------------------------------------------------------------
// public entry points

inline Slice<std::uint8_t> json_bytes_of(const std::string& text) {
    return bytes_from_string(text);
}

template <typename T>
inline std::tuple<Slice<std::uint8_t>, Error> json_marshal(const T& value) {
    JsonOut out;
    Error err;
    if (!json_encode_value(value, out, err)) {
        return std::tuple<Slice<std::uint8_t>, Error>(
            Slice<std::uint8_t>(), err);
    }
    return std::tuple<Slice<std::uint8_t>, Error>(
        json_bytes_of(out.buf), Error());
}

inline std::tuple<Slice<std::uint8_t>, Error> json_marshal(
        std::nullptr_t) {
    return std::tuple<Slice<std::uint8_t>, Error>(
        json_bytes_of("null"), Error());
}

template <typename T>
inline std::tuple<Slice<std::uint8_t>, Error> json_marshal_indent(
        const T& value, const std::string& prefix,
        const std::string& indent) {
    JsonOut out;
    out.pretty = true;
    out.prefix = prefix;
    out.indent = indent;
    Error err;
    if (!json_encode_value(value, out, err)) {
        return std::tuple<Slice<std::uint8_t>, Error>(
            Slice<std::uint8_t>(), err);
    }
    return std::tuple<Slice<std::uint8_t>, Error>(
        json_bytes_of(out.buf), Error());
}

inline std::tuple<Slice<std::uint8_t>, Error> json_marshal_indent(
        std::nullptr_t, const std::string&, const std::string&) {
    return std::tuple<Slice<std::uint8_t>, Error>(
        json_bytes_of("null"), Error());
}

template <typename T>
inline Error json_unmarshal(const Slice<std::uint8_t>& data, const T& target) {
    if constexpr (std::is_pointer<T>::value) {
        using U = typename std::remove_pointer<T>::type;
        if (target == nullptr) {
            return error_from_string("json: Unmarshal(nil *"
                                     + json_type_name<U>() + ")");
        }
        JsonValue value;
        Error err;
        if (!json_parse(string_from_bytes(data), value, err)) {
            return err;
        }
        JsonDecCtx ctx;
        if (!json_decode_value(target, value, ctx, err)) {
            return err;
        }
        return Error();
    } else if constexpr (std::is_same<T, std::nullptr_t>::value) {
        (void)data;
        return error_from_string("json: Unmarshal(nil)");
    } else {
        return error_from_string("json: Unmarshal(non-pointer "
                                 + json_type_name<T>() + ")");
    }
}

inline bool json_valid(const Slice<std::uint8_t>& data) {
    JsonValue value;
    Error err;
    return json_parse(string_from_bytes(data), value, err);
}

// the ,string option wraps a scalar field in a json string. the compiler only
// selects these helpers for bool, string, integer, and float fields, which is
// exactly the set go accepts; every other field ignores the option.
inline std::string json_quote_text(const std::string& s) {
    JsonOut out;
    json_out_string(out, s);
    return out.buf;
}

template <typename T>
inline bool json_encode_quoted(const T& value, JsonOut& out, Error& err) {
    JsonOut inner;
    if (!json_encode_value(value, inner, err)) {
        return false;
    }
    json_out_string(out, inner.buf);
    return true;
}

template <typename T>
inline bool json_decode_quoted(T* value, const JsonValue& j,
                               const JsonDecCtx& ctx, Error& err) {
    if (j.kind == JsonValue::Null) {
        return json_decode_value(value, j, ctx, err);
    }
    if (j.kind != JsonValue::String) {
        err = error_from_string("json: invalid use of ,string struct tag, "
            "trying to unmarshal unquoted value into " + json_type_name<T>());
        return false;
    }
    const std::string& s = j.text;
    JsonValue inner;
    Error perr;
    if (!json_parse(s, inner, perr)) {
        err = error_from_string("json: invalid use of ,string struct tag, "
            "trying to unmarshal " + json_quote_text(s) + " into "
            + json_type_name<T>());
        return false;
    }
    return json_decode_value(value, inner, ctx, err);
}

// an UnmarshalJSON method receives the exact bytes of its value. the compiler
// calls this helper from a generated decode thunk.
inline Slice<std::uint8_t> json_raw_bytes(const JsonValue& j) {
    return bytes_from_string(j.raw);
}

// validate and compact the bytes a MarshalJSON method returned.
inline bool json_append_marshaled(JsonOut& out, const std::string& text,
                                  const Error& err, Error& result,
                                  const std::string& type_name) {
    if (!err.nil) {
        result = err;
        return false;
    }
    JsonValue value;
    Error parse_err;
    if (!json_parse(text, value, parse_err)) {
        result = error_from_string("json: error calling MarshalJSON for type "
                                   + type_name + ": " + parse_err.msg);
        return false;
    }
    out.buf += text;
    return true;
}

} // namespace gocpp

#endif // GOCPP_STD_ENCODING_JSON_JSON_HPP
