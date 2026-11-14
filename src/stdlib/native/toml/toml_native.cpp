#include "stdlib/native/toml/toml_native.h"

#include "stdlib/native/native_util.h"

#include <cerrno>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <string>
#include <vector>

namespace virex {

namespace {

using native::list;
using native::real;
using native::text;
using native::want_map;
using native::want_text;

constexpr int toml_max_depth = 128;
constexpr std::uint64_t positive_max = (static_cast<std::uint64_t>(1) << 62) - 1;
constexpr std::uint64_t negative_max = static_cast<std::uint64_t>(1) << 62;

bool space(char c) {
    return c == ' ' || c == '\t';
}

bool newline_char(char c) {
    return c == '\n' || c == '\r';
}

bool digit(char c) {
    return c >= '0' && c <= '9';
}

bool key_char(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || digit(c) ||
           c == '_' || c == '-';
}

bool delimiter(char c) {
    return space(c) || newline_char(c) || c == ',' || c == ']' || c == '}' ||
           c == '#';
}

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

void append_codepoint(std::string& out, std::uint32_t cp) {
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
}

class toml_reader {
public:
    toml_reader(native_context& ctx, const std::string& source)
        : ctx_(ctx), text_(source) {}

    object_header* parse() {
        root_ = ctx_.h.alloc_map();
        current_ = root_;
        while (true) {
            skip_blank();
            if (done()) {
                break;
            }
            if (text_[pos_] == '[') {
                parse_header();
            } else {
                parse_assignment();
            }
            end_of_line();
        }
        return root_;
    }

private:
    [[noreturn]] void fail(const std::string& what) const {
        std::size_t line = 1;
        for (std::size_t i = 0; i < pos_ && i < text_.size(); ++i) {
            if (text_[i] == '\n') {
                ++line;
            }
        }
        throw vm_error("toml_parse: line " + std::to_string(line) + ": " + what,
                       ctx_.pc);
    }

    bool done() const { return pos_ >= text_.size(); }

    bool starts_with(const char* word) const {
        return text_.compare(pos_, std::char_traits<char>::length(word), word) ==
               0;
    }

    void skip_inline() {
        while (!done() && space(text_[pos_])) {
            ++pos_;
        }
    }

    void skip_comment() {
        while (!done() && !newline_char(text_[pos_])) {
            ++pos_;
        }
    }

    void skip_blank() {
        while (!done()) {
            const char c = text_[pos_];
            if (space(c) || newline_char(c)) {
                ++pos_;
                continue;
            }
            if (c == '#') {
                skip_comment();
                continue;
            }
            break;
        }
    }

    void skip_array_space() {
        while (!done()) {
            const char c = text_[pos_];
            if (space(c) || newline_char(c)) {
                ++pos_;
                continue;
            }
            if (c == '#') {
                skip_comment();
                continue;
            }
            break;
        }
    }

    void end_of_line() {
        skip_inline();
        if (!done() && text_[pos_] == '#') {
            skip_comment();
        }
        if (done()) {
            return;
        }
        if (text_[pos_] == '\r') {
            ++pos_;
            if (!done() && text_[pos_] == '\n') {
                ++pos_;
            }
            return;
        }
        if (text_[pos_] == '\n') {
            ++pos_;
            return;
        }
        fail("expected the end of the line");
    }

    void enter() {
        if (depth_ + 1 > toml_max_depth) {
            fail("nested too deeply");
        }
        ++depth_;
    }

    void leave() { --depth_; }

    value make_key(const std::string& key) { return text(ctx_, key); }

    bool get(object_header* map, const std::string& key, value& out) {
        return ctx_.h.map_get(map, make_key(key), out);
    }

    bool has(object_header* map, const std::string& key) {
        return ctx_.h.map_has(map, make_key(key));
    }

    void put(object_header* map, const std::string& key, value v) {
        ctx_.h.map_set(map, make_key(key), v);
    }

    object_header* descend(value v, const char* what) {
        object_header* object = ctx_.h.object_of(v);
        if (object != nullptr && object->kind == obj_kind::map) {
            return object;
        }
        if (object != nullptr && object->kind == obj_kind::list &&
            object->length > 0) {
            object_header* last =
                ctx_.h.object_of(list_data(object)[object->length - 1]);
            if (last != nullptr && last->kind == obj_kind::map) {
                return last;
            }
        }
        fail(std::string(what) + " is not a table");
    }

    std::string parse_key() {
        if (done()) {
            fail("expected a key");
        }
        if (text_[pos_] == '"') {
            return parse_basic(false);
        }
        if (text_[pos_] == '\'') {
            return parse_literal(false);
        }
        const std::size_t start = pos_;
        while (!done() && key_char(text_[pos_])) {
            ++pos_;
        }
        if (pos_ == start) {
            fail("expected a key");
        }
        return text_.substr(start, pos_ - start);
    }

    std::vector<std::string> parse_key_path() {
        std::vector<std::string> path;
        while (true) {
            skip_inline();
            path.push_back(parse_key());
            skip_inline();
            if (!done() && text_[pos_] == '.') {
                ++pos_;
                continue;
            }
            break;
        }
        return path;
    }

    void parse_header() {
        ++pos_;
        bool array = false;
        if (!done() && text_[pos_] == '[') {
            array = true;
            ++pos_;
        }
        std::vector<std::string> path = parse_key_path();
        skip_inline();
        if (done() || text_[pos_] != ']') {
            fail("expected ] after a table name");
        }
        ++pos_;
        if (array) {
            if (done() || text_[pos_] != ']') {
                fail("expected a closing double bracket");
            }
            ++pos_;
            append_table(path);
        } else {
            current_ = resolve_table(path);
        }
    }

    void parse_assignment() {
        const std::vector<std::string> path = parse_key_path();
        skip_inline();
        if (done() || text_[pos_] != '=') {
            fail("expected = after a key");
        }
        ++pos_;
        skip_inline();
        if (done()) {
            fail("expected a value");
        }
        const value v = parse_value();
        assign(current_, path, v);
    }

    object_header* resolve_table(const std::vector<std::string>& path) {
        object_header* object = root_;
        for (const std::string& key : path) {
            value found = null_value;
            if (get(object, key, found)) {
                object = descend(found, "table name");
            } else {
                object_header* next = ctx_.h.alloc_map();
                put(object, key, make_obj(next));
                object = next;
            }
        }
        return object;
    }

    void append_table(const std::vector<std::string>& path) {
        object_header* parent = root_;
        for (std::size_t i = 0; i + 1 < path.size(); ++i) {
            value found = null_value;
            if (get(parent, path[i], found)) {
                parent = descend(found, "array of tables");
            } else {
                object_header* next = ctx_.h.alloc_map();
                put(parent, path[i], make_obj(next));
                parent = next;
            }
        }
        const std::string& last = path.back();
        value found = null_value;
        if (get(parent, last, found)) {
            object_header* existing = ctx_.h.object_of(found);
            if (existing == nullptr || existing->kind != obj_kind::list) {
                fail("a table with this name already exists");
            }
            object_header* row = ctx_.h.alloc_map();
            ctx_.h.list_push(existing, make_obj(row));
            current_ = row;
            return;
        }
        object_header* rows = ctx_.h.alloc_list(0);
        put(parent, last, make_obj(rows));
        object_header* row = ctx_.h.alloc_map();
        ctx_.h.list_push(rows, make_obj(row));
        current_ = row;
    }

    void assign(object_header* base, const std::vector<std::string>& path,
                value v) {
        object_header* object = base;
        for (std::size_t i = 0; i + 1 < path.size(); ++i) {
            value found = null_value;
            if (get(object, path[i], found)) {
                object = descend(found, "dotted key");
            } else {
                object_header* next = ctx_.h.alloc_map();
                put(object, path[i], make_obj(next));
                object = next;
            }
        }
        if (has(object, path.back())) {
            fail("duplicate key: " + path.back());
        }
        put(object, path.back(), v);
    }

    value parse_value() {
        if (done()) {
            fail("expected a value");
        }
        const char c = text_[pos_];
        if (c == '"') {
            return text(ctx_,
                        parse_basic(text_.compare(pos_, 3, "\"\"\"") == 0));
        }
        if (c == '\'') {
            return text(ctx_,
                        parse_literal(text_.compare(pos_, 3, "'''") == 0));
        }
        if (c == '[') {
            return parse_array();
        }
        if (c == '{') {
            return parse_inline_table();
        }
        if (c == 't') {
            return parse_word("true", make_int(1));
        }
        if (c == 'f') {
            return parse_word("false", make_int(0));
        }
        if (c == 'i') {
            return parse_word("inf",
                              real(ctx_, std::numeric_limits<double>::infinity()));
        }
        if (c == 'n') {
            return parse_word(
                "nan", real(ctx_, std::numeric_limits<double>::quiet_NaN()));
        }
        if (c == '+' || c == '-' || digit(c)) {
            if (digit(c) && looks_like_date()) {
                return parse_date_text();
            }
            return parse_number();
        }
        fail("unexpected character in a value");
    }

    value parse_word(const char* word, value v) {
        if (!starts_with(word)) {
            fail(std::string("expected ") + word);
        }
        pos_ += std::char_traits<char>::length(word);
        if (!done() && !delimiter(text_[pos_])) {
            fail("a literal runs into another token");
        }
        return v;
    }

    bool looks_like_date() const {
        if (pos_ + 10 <= text_.size() && digit(text_[pos_]) &&
            digit(text_[pos_ + 1]) && digit(text_[pos_ + 2]) &&
            digit(text_[pos_ + 3]) && text_[pos_ + 4] == '-' &&
            digit(text_[pos_ + 5]) && digit(text_[pos_ + 6]) &&
            text_[pos_ + 7] == '-' && digit(text_[pos_ + 8]) &&
            digit(text_[pos_ + 9])) {
            return true;
        }
        return pos_ + 8 <= text_.size() && digit(text_[pos_]) &&
               digit(text_[pos_ + 1]) && text_[pos_ + 2] == ':' &&
               digit(text_[pos_ + 3]) && digit(text_[pos_ + 4]) &&
               text_[pos_ + 5] == ':' && digit(text_[pos_ + 6]) &&
               digit(text_[pos_ + 7]);
    }

    value parse_date_text() {
        const std::size_t start = pos_;
        while (!done() && !newline_char(text_[pos_]) && text_[pos_] != ',' &&
               text_[pos_] != ']' && text_[pos_] != '}' && text_[pos_] != '#') {
            ++pos_;
        }
        std::size_t end = pos_;
        while (end > start && space(text_[end - 1])) {
            --end;
        }
        if (end == start) {
            fail("empty date or time");
        }
        return text(ctx_, text_.substr(start, end - start));
    }

    std::uint64_t parse_radix(int base, const char* what) {
        std::uint64_t value = 0;
        bool any = false;
        bool underscore = false;
        while (!done()) {
            const char c = text_[pos_];
            if (c == '_') {
                if (!any || underscore) {
                    fail(std::string(what) + ": bad underscore");
                }
                underscore = true;
                ++pos_;
                continue;
            }
            int digit_value = -1;
            if (c >= '0' && c <= '9') {
                digit_value = c - '0';
            } else if (c >= 'a' && c <= 'f') {
                digit_value = c - 'a' + 10;
            } else if (c >= 'A' && c <= 'F') {
                digit_value = c - 'A' + 10;
            }
            if (digit_value < 0 || digit_value >= base) {
                break;
            }
            if (value >
                (std::numeric_limits<std::uint64_t>::max() -
                 static_cast<std::uint64_t>(digit_value)) /
                    static_cast<std::uint64_t>(base)) {
                fail(std::string(what) + ": integer is too large");
            }
            value =
                value * static_cast<std::uint64_t>(base) +
                static_cast<std::uint64_t>(digit_value);
            any = true;
            underscore = false;
            ++pos_;
        }
        if (!any || underscore) {
            fail(std::string(what) + ": expected digits");
        }
        return value;
    }

    bool scan_digits(std::string& out) {
        bool any = false;
        bool underscore = false;
        while (!done()) {
            const char c = text_[pos_];
            if (digit(c)) {
                out.push_back(c);
                any = true;
                underscore = false;
                ++pos_;
                continue;
            }
            if (c == '_') {
                if (!any || underscore) {
                    fail("bad underscore in a number");
                }
                underscore = true;
                ++pos_;
                continue;
            }
            break;
        }
        if (underscore) {
            fail("number ends with an underscore");
        }
        return any;
    }

    value parse_number() {
        bool negative = false;
        if (!done() && (text_[pos_] == '+' || text_[pos_] == '-')) {
            negative = text_[pos_] == '-';
            ++pos_;
        }
        if (done()) {
            fail("expected a number");
        }
        if (starts_with("inf")) {
            pos_ += 3;
            if (!done() && !delimiter(text_[pos_])) {
                fail("a number runs into another token");
            }
            return real(ctx_, negative ? -std::numeric_limits<double>::infinity()
                                       : std::numeric_limits<double>::infinity());
        }
        if (starts_with("nan")) {
            pos_ += 3;
            if (!done() && !delimiter(text_[pos_])) {
                fail("a number runs into another token");
            }
            return real(ctx_,
                        negative
                            ? -std::numeric_limits<double>::quiet_NaN()
                            : std::numeric_limits<double>::quiet_NaN());
        }

        std::uint64_t magnitude = 0;
        bool is_float = false;
        std::string token;
        if (text_[pos_] == '0' && pos_ + 1 < text_.size() &&
            (text_[pos_ + 1] == 'x' || text_[pos_ + 1] == 'X' ||
             text_[pos_ + 1] == 'o' || text_[pos_ + 1] == 'O' ||
             text_[pos_ + 1] == 'b' || text_[pos_ + 1] == 'B')) {
            const char marker = text_[pos_ + 1];
            int base = 10;
            if (marker == 'x' || marker == 'X') {
                base = 16;
            } else if (marker == 'o' || marker == 'O') {
                base = 8;
            } else {
                base = 2;
            }
            pos_ += 2;
            magnitude = parse_radix(base, "toml_parse");
        } else {
            std::string whole;
            if (!scan_digits(whole)) {
                fail("expected a number");
            }
            if (whole.size() > 1 && whole[0] == '0') {
                fail("integers cannot start with a zero");
            }
            token = whole;
            if (!done() && text_[pos_] == '.') {
                is_float = true;
                token.push_back('.');
                ++pos_;
                std::string fraction;
                if (!scan_digits(fraction)) {
                    fail("a fraction needs digits");
                }
                token += fraction;
            }
            if (!done() && (text_[pos_] == 'e' || text_[pos_] == 'E')) {
                is_float = true;
                token.push_back('e');
                ++pos_;
                if (!done() && (text_[pos_] == '+' || text_[pos_] == '-')) {
                    token.push_back(text_[pos_]);
                    ++pos_;
                }
                std::string exponent;
                if (!scan_digits(exponent)) {
                    fail("an exponent needs digits");
                }
                token += exponent;
            }
            if (!is_float) {
                const std::uint64_t limit =
                    negative ? negative_max : positive_max;
                for (char c : token) {
                    const std::uint64_t digit_value =
                        static_cast<std::uint64_t>(c - '0');
                    if (magnitude > (limit - digit_value) / 10) {
                        fail("integer is too large");
                    }
                    magnitude = magnitude * 10 + digit_value;
                }
            }
        }

        if (!done() && !delimiter(text_[pos_])) {
            fail("a number runs into another token");
        }
        if (is_float) {
            std::string signed_token = negative ? "-" + token : token;
            errno = 0;
            char* end = nullptr;
            const double parsed = std::strtod(signed_token.c_str(), &end);
            if (end == nullptr || *end != '\0' || errno == ERANGE) {
                fail("bad float");
            }
            return real(ctx_, parsed);
        }
        if (negative ? magnitude > negative_max : magnitude > positive_max) {
            fail("integer is out of range");
        }
        const std::int64_t value =
            negative ? -static_cast<std::int64_t>(magnitude)
                     : static_cast<std::int64_t>(magnitude);
        return make_int(value);
    }

    char read_escape_char() {
        if (done()) {
            fail("unfinished escape");
        }
        const char c = text_[pos_++];
        switch (c) {
        case 'b':
            return '\b';
        case 't':
            return '\t';
        case 'n':
            return '\n';
        case 'f':
            return '\f';
        case 'r':
            return '\r';
        case '"':
            return '"';
        case '\\':
            return '\\';
        default:
            fail("unknown escape");
        }
    }

    std::uint32_t read_codepoint(std::size_t count) {
        std::uint32_t out = 0;
        for (std::size_t i = 0; i < count; ++i) {
            if (done()) {
                fail("unfinished unicode escape");
            }
            const int d = hex_digit(text_[pos_]);
            if (d < 0) {
                fail("bad unicode escape");
            }
            out = (out << 4) | static_cast<std::uint32_t>(d);
            ++pos_;
        }
        if (out > 0x10ffff || (out >= 0xd800 && out <= 0xdfff)) {
            fail("invalid unicode scalar value");
        }
        return out;
    }

    bool line_ending_escape() {
        const std::size_t save = pos_;
        while (!done() && space(text_[pos_])) {
            ++pos_;
        }
        if (done() || !newline_char(text_[pos_])) {
            pos_ = save;
            return false;
        }
        if (text_[pos_] == '\r') {
            ++pos_;
            if (!done() && text_[pos_] == '\n') {
                ++pos_;
            }
        } else {
            ++pos_;
        }
        while (!done() &&
               (space(text_[pos_]) || newline_char(text_[pos_]))) {
            ++pos_;
        }
        return true;
    }

    std::string parse_basic(bool multiline) {
        if (multiline) {
            pos_ += 3;
            if (!done() && text_[pos_] == '\r') {
                ++pos_;
                if (!done() && text_[pos_] == '\n') {
                    ++pos_;
                }
            } else if (!done() && text_[pos_] == '\n') {
                ++pos_;
            }
        } else {
            ++pos_;
        }
        std::string out;
        while (!done()) {
            if (multiline && text_.compare(pos_, 3, "\"\"\"") == 0) {
                std::size_t count = 0;
                while (!done() && text_[pos_] == '"') {
                    ++count;
                    ++pos_;
                }
                for (std::size_t i = 3; i < count; ++i) {
                    out.push_back('"');
                }
                return out;
            }
            const char c = text_[pos_++];
            if (!multiline && c == '"') {
                return out;
            }
            if (c == '\\') {
                if (multiline && line_ending_escape()) {
                    continue;
                }
                if (done()) {
                    fail("unfinished escape");
                }
                const char escaped = text_[pos_];
                if (escaped == 'u') {
                    ++pos_;
                    append_codepoint(out, read_codepoint(4));
                } else if (escaped == 'U') {
                    ++pos_;
                    append_codepoint(out, read_codepoint(8));
                } else {
                    out.push_back(read_escape_char());
                }
                continue;
            }
            if (!multiline && newline_char(c)) {
                fail("a single line string ended before its quote");
            }
            if (static_cast<unsigned char>(c) < 0x20 && c != '\t' &&
                !(multiline && newline_char(c))) {
                fail("control character in a string");
            }
            out.push_back(c);
        }
        fail("unterminated string");
    }

    std::string parse_literal(bool multiline) {
        if (multiline) {
            pos_ += 3;
            if (!done() && text_[pos_] == '\r') {
                ++pos_;
                if (!done() && text_[pos_] == '\n') {
                    ++pos_;
                }
            } else if (!done() && text_[pos_] == '\n') {
                ++pos_;
            }
        } else {
            ++pos_;
        }
        std::string out;
        while (!done()) {
            if (multiline && text_.compare(pos_, 3, "'''") == 0) {
                std::size_t count = 0;
                while (!done() && text_[pos_] == '\'') {
                    ++count;
                    ++pos_;
                }
                for (std::size_t i = 3; i < count; ++i) {
                    out.push_back('\'');
                }
                return out;
            }
            const char c = text_[pos_++];
            if (!multiline && c == '\'') {
                return out;
            }
            if (!multiline && newline_char(c)) {
                fail("a single line string ended before its quote");
            }
            if (static_cast<unsigned char>(c) < 0x20 && c != '\t' &&
                !(multiline && newline_char(c))) {
                fail("control character in a string");
            }
            out.push_back(c);
        }
        fail("unterminated string");
    }

    value parse_array() {
        enter();
        ++pos_;
        std::vector<value> items;
        while (true) {
            skip_array_space();
            if (done()) {
                fail("unterminated array");
            }
            if (text_[pos_] == ']') {
                ++pos_;
                break;
            }
            items.push_back(parse_value());
            skip_array_space();
            if (done()) {
                fail("unterminated array");
            }
            if (text_[pos_] == ',') {
                ++pos_;
                continue;
            }
            if (text_[pos_] == ']') {
                ++pos_;
                break;
            }
            fail("expected a comma or ] in an array");
        }
        leave();
        return list(ctx_, items);
    }

    value parse_inline_table() {
        enter();
        ++pos_;
        object_header* map = ctx_.h.alloc_map();
        skip_inline();
        if (done()) {
            fail("unterminated inline table");
        }
        if (text_[pos_] == '}') {
            ++pos_;
            leave();
            return make_obj(map);
        }
        while (true) {
            const std::vector<std::string> path = parse_key_path();
            skip_inline();
            if (done() || text_[pos_] != '=') {
                fail("expected = in an inline table");
            }
            ++pos_;
            skip_inline();
            if (done()) {
                fail("expected a value in an inline table");
            }
            const value v = parse_value();
            assign(map, path, v);
            skip_inline();
            if (done()) {
                fail("unterminated inline table");
            }
            if (text_[pos_] == ',') {
                ++pos_;
                skip_inline();
                if (!done() && text_[pos_] == '}') {
                    fail("an inline table cannot end with a comma");
                }
                continue;
            }
            if (text_[pos_] == '}') {
                ++pos_;
                break;
            }
            fail("expected a comma or } in an inline table");
        }
        leave();
        return make_obj(map);
    }

    native_context& ctx_;
    const std::string& text_;
    std::size_t pos_ = 0;
    int depth_ = 0;
    object_header* root_ = nullptr;
    object_header* current_ = nullptr;
};

std::vector<std::string> path_from_text(native_context& ctx,
                                        const std::string& source,
                                        const char* what) {
    std::vector<std::string> path;
    std::size_t start = 0;
    while (true) {
        const std::size_t at = source.find('.', start);
        const std::string part =
            at == std::string::npos ? source.substr(start)
                                    : source.substr(start, at - start);
        if (part.empty()) {
            throw vm_error(std::string(what) + ": empty path segment", ctx.pc);
        }
        path.push_back(part);
        if (at == std::string::npos) {
            break;
        }
        start = at + 1;
    }
    return path;
}

std::vector<std::string> path_arg(native_context& ctx, value v, const char* what) {
    object_header* object = ctx.h.object_of(v);
    if (object != nullptr && object->kind == obj_kind::string) {
        return path_from_text(ctx, want_text(ctx, v, what), what);
    }
    if (object != nullptr && object->kind == obj_kind::list) {
        std::vector<std::string> out;
        out.reserve(object->length);
        for (std::uint32_t i = 0; i < object->length; ++i) {
            out.push_back(want_text(ctx, list_data(object)[i], what));
        }
        return out;
    }
    throw vm_error(std::string(what) + " expects a dotted path or a list of keys",
                   ctx.pc);
}

bool step(native_context& ctx, object_header* object, const std::string& key,
          value& out, const char* what) {
    if (object->kind == obj_kind::map) {
        return ctx.h.map_get(object, native::text(ctx, key), out);
    }
    if (object->kind == obj_kind::list) {
        if (key.empty() || object->length == 0) {
            return false;
        }
        std::uint64_t index = 0;
        bool numeric = true;
        for (char c : key) {
            if (!digit(c)) {
                numeric = false;
                break;
            }
            index = index * 10 + static_cast<unsigned>(c - '0');
        }
        if (!numeric) {
            // a name after an array of tables selects the last row, which is
            // how a table that follows [[name]] is written.
            object_header* last =
                ctx.h.object_of(list_data(object)[object->length - 1]);
            if (last == nullptr) {
                return false;
            }
            return step(ctx, last, key, out, what);
        }
        if (index >= object->length) {
            return false;
        }
        out = list_data(object)[index];
        return true;
    }
    (void)what;
    return false;
}

value n_parse(native_context& ctx, const value* args, std::size_t) {
    const std::string source = want_text(ctx, args[0], "toml_parse");
    toml_reader reader(ctx, source);
    return make_obj(reader.parse());
}

value n_get(native_context& ctx, const value* args, std::size_t argc) {
    object_header* root = want_map(ctx, args[0], "toml_get");
    const std::vector<std::string> path = path_arg(ctx, args[1], "toml_get");
    object_header* current = root;
    for (std::size_t i = 0; i < path.size(); ++i) {
        value found = null_value;
        if (!step(ctx, current, path[i], found, "toml_get")) {
            if (argc > 2) {
                return args[2];
            }
            return null_value;
        }
        if (i + 1 == path.size()) {
            return found;
        }
        object_header* next = ctx.h.object_of(found);
        if (next == nullptr || (next->kind != obj_kind::map &&
                                next->kind != obj_kind::list)) {
            if (argc > 2) {
                return args[2];
            }
            return null_value;
        }
        current = next;
    }
    return null_value;
}

value n_has(native_context& ctx, const value* args, std::size_t) {
    object_header* root = want_map(ctx, args[0], "toml_has");
    const std::vector<std::string> path = path_arg(ctx, args[1], "toml_has");
    object_header* current = root;
    for (std::size_t i = 0; i < path.size(); ++i) {
        value found = null_value;
        if (!step(ctx, current, path[i], found, "toml_has")) {
            return make_int(0);
        }
        if (i + 1 == path.size()) {
            return make_int(1);
        }
        object_header* next = ctx.h.object_of(found);
        if (next == nullptr || (next->kind != obj_kind::map &&
                                next->kind != obj_kind::list)) {
            return make_int(0);
        }
        current = next;
    }
    return make_int(0);
}

} // namespace

const native_entry toml_native_table[] = {
    {"toml_parse", 1, n_parse},
    {"toml_get", 2, n_get, 2, 3},
    {"toml_has", 2, n_has},
};

const std::size_t toml_native_count =
    sizeof(toml_native_table) / sizeof(toml_native_table[0]);

} // namespace virex
