#include "stdlib/native/json/json_native.h"

#include "bytecode/program.h"
#include "common/error.h"
#include "gc/heap/heap.h"
#include "stdlib/numeric/numeric.h"

#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

namespace virex {

namespace {

constexpr int json_max_depth = 256;

std::string want_text(native_context& ctx, value v, const char* what) {
    object_header* o = ctx.h.object_of(v);
    if (o == nullptr || o->kind != obj_kind::string) {
        throw vm_error(std::string(what) + " expects a string", ctx.pc);
    }
    return std::string(string_data(o), o->length);
}

value make_text(native_context& ctx, const std::string& text) {
    return make_obj(ctx.h.alloc_string(text.data(), text.size()));
}

void append_utf8(std::string& out, std::uint32_t cp) {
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

class json_reader {
public:
    json_reader(native_context& ctx, const std::string& text)
        : ctx_(ctx), text_(text) {}

    value parse() {
        value out = parse_value();
        skip_space();
        if (pos_ != text_.size()) {
            fail("trailing text");
        }
        return out;
    }

private:
    [[noreturn]] void fail(const char* what) const {
        throw vm_error(std::string("json_decode: ") + what, ctx_.pc);
    }

    bool done() const { return pos_ >= text_.size(); }

    char current() const {
        if (done()) {
            fail("unexpected end of input");
        }
        return text_[pos_];
    }

    void skip_space() {
        while (!done()) {
            char c = text_[pos_];
            if (c != ' ' && c != '\t' && c != '\n' && c != '\r') {
                break;
            }
            ++pos_;
        }
    }

    bool accept(char c) {
        skip_space();
        if (!done() && text_[pos_] == c) {
            ++pos_;
            return true;
        }
        return false;
    }

    bool accept_word(const char* word) {
        skip_space();
        std::size_t len = std::string(word).size();
        if (text_.compare(pos_, len, word) != 0) {
            return false;
        }
        pos_ += len;
        return true;
    }

    struct depth_guard {
        int& depth;
        explicit depth_guard(int& d) : depth(d) { ++depth; }
        ~depth_guard() { --depth; }
    };

    void enter() {
        if (depth_ + 1 > json_max_depth) {
            fail("nested too deeply");
        }
    }

    value parse_value() {
        skip_space();
        char c = current();
        if (c == 'n') {
            if (!accept_word("null")) {
                fail("bad literal");
            }
            return null_value;
        }
        if (c == 't') {
            if (!accept_word("true")) {
                fail("bad literal");
            }
            return make_bool(true);
        }
        if (c == 'f') {
            if (!accept_word("false")) {
                fail("bad literal");
            }
            return make_bool(false);
        }
        if (c == '"') {
            return parse_string();
        }
        if (c == '[') {
            return parse_array();
        }
        if (c == '{') {
            return parse_object();
        }
        if (c == '-' || (c >= '0' && c <= '9')) {
            return parse_number();
        }
        fail("unexpected character");
    }

    value parse_string() {
        if (current() != '"') {
            fail("expected a string");
        }
        ++pos_;
        std::string out;
        while (!done()) {
            unsigned char c = static_cast<unsigned char>(text_[pos_++]);
            if (c == '"') {
                return make_text(ctx_, out);
            }
            if (c == '\\') {
                if (done()) {
                    fail("unterminated escape");
                }
                char esc = text_[pos_++];
                switch (esc) {
                case '"': out += '"'; break;
                case '\\': out += '\\'; break;
                case '/': out += '/'; break;
                case 'b': out += '\b'; break;
                case 'f': out += '\f'; break;
                case 'n': out += '\n'; break;
                case 'r': out += '\r'; break;
                case 't': out += '\t'; break;
                case 'u': {
                    std::uint32_t cp = parse_hex4();
                    // A high surrogate is only half a character; the low half has to arrive before UTF-8 gets involved.
                    // unicode escapes arrive in 16-bit pieces. a high surrogate on its own is not a character.
                    // get the low half, validate the pair, then build the code point.
                    // no need to invent new characters because the input got lazy.
                    if (cp >= 0xd800 && cp <= 0xdbff) {
                        if (pos_ + 1 >= text_.size() || text_[pos_] != '\\' ||
                            text_[pos_ + 1] != 'u') {
                            fail("missing low surrogate");
                        }
                        pos_ += 2;
                        std::uint32_t low = parse_hex4();
                        if (low < 0xdc00 || low > 0xdfff) {
                            fail("bad low surrogate");
                        }
                        cp = 0x10000 + ((cp - 0xd800) << 10) + (low - 0xdc00);
                    } else if (cp >= 0xdc00 && cp <= 0xdfff) {
                        fail("unexpected low surrogate");
                    }
                    append_utf8(out, cp);
                    break;
                }
                default:
                    fail("bad escape");
                }
                continue;
            }
            if (c < 0x20) {
                fail("control byte in a string");
            }
            out += static_cast<char>(c);
        }
        fail("unterminated string");
    }

    std::uint32_t parse_hex4() {
        if (pos_ + 4 > text_.size()) {
            fail("short unicode escape");
        }
        std::uint32_t cp = 0;
        for (int i = 0; i < 4; ++i) {
            int d = hex_digit(text_[pos_++]);
            if (d < 0) {
                fail("bad unicode escape");
            }
            cp = (cp << 4) | static_cast<std::uint32_t>(d);
        }
        return cp;
    }

    value parse_array() {
        enter();
        depth_guard guard(depth_);
        ++pos_;
        object_header* list = ctx_.h.alloc_list(0);
        if (accept(']')) {
            return make_obj(list);
        }
        while (true) {
            value item = parse_value();
            ctx_.h.list_push(list, item);
            if (accept(']')) {
                break;
            }
            if (!accept(',')) {
                fail("expected , or ]");
            }
        }
        return make_obj(list);
    }

    value parse_object() {
        enter();
        depth_guard guard(depth_);
        ++pos_;
        object_header* map = ctx_.h.alloc_map();
        if (accept('}')) {
            return make_obj(map);
        }
        while (true) {
            skip_space();
            if (current() != '"') {
                fail("object keys must be strings");
            }
            value key = parse_string();
            if (!accept(':')) {
                fail("expected :");
            }
            value item = parse_value();
            ctx_.h.map_set(map, key, item);
            if (accept('}')) {
                break;
            }
            if (!accept(',')) {
                fail("expected , or }");
            }
        }
        return make_obj(map);
    }

    value parse_number() {
        std::size_t start = pos_;
        bool real = false;
        if (!done() && text_[pos_] == '-') {
            ++pos_;
        }
        if (done() || text_[pos_] < '0' || text_[pos_] > '9') {
            fail("bad number");
        }
        if (text_[pos_] == '0') {
            ++pos_;
            if (!done() && text_[pos_] >= '0' && text_[pos_] <= '9') {
                fail("leading zero in a number");
            }
        } else {
            while (!done() && text_[pos_] >= '0' && text_[pos_] <= '9') {
                ++pos_;
            }
        }
        if (!done() && text_[pos_] == '.') {
            real = true;
            ++pos_;
            if (done() || text_[pos_] < '0' || text_[pos_] > '9') {
                fail("bad fraction");
            }
            while (!done() && text_[pos_] >= '0' && text_[pos_] <= '9') {
                ++pos_;
            }
        }
        if (!done() && (text_[pos_] == 'e' || text_[pos_] == 'E')) {
            real = true;
            ++pos_;
            if (!done() && (text_[pos_] == '+' || text_[pos_] == '-')) {
                ++pos_;
            }
            if (done() || text_[pos_] < '0' || text_[pos_] > '9') {
                fail("bad exponent");
            }
            while (!done() && text_[pos_] >= '0' && text_[pos_] <= '9') {
                ++pos_;
            }
        }

        std::string token = text_.substr(start, pos_ - start);
        if (!real) {
            errno = 0;
            char* stop = nullptr;
            long long n = std::strtoll(token.c_str(), &stop, 10);
            const long long limit = (1ll << 62) - 1;
            if (errno != ERANGE && stop != nullptr && *stop == '\0' &&
                n <= limit && n >= -limit) {
                return make_int(static_cast<std::int64_t>(n));
            }
        }
        errno = 0;
        char* stop = nullptr;
        double d = std::strtod(token.c_str(), &stop);
        if (errno == ERANGE || stop == nullptr || *stop != '\0' ||
            !std::isfinite(d)) {
            fail("number is out of range");
        }
        return make_real_value(ctx_.h, d);
    }

    native_context& ctx_;
    const std::string& text_;
    std::size_t pos_ = 0;
    int depth_ = 0;
};

void escape_text(const std::string& text, std::string& out) {
    static const char hex[] = "0123456789abcdef";
    out += '"';
    for (unsigned char c : text) {
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\b': out += "\\b"; break;
        case '\f': out += "\\f"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (c < 0x20) {
                out += "\\u00";
                out += hex[(c >> 4) & 0xf];
                out += hex[c & 0xf];
            } else {
                out += static_cast<char>(c);
            }
            break;
        }
    }
    out += '"';
}

void encode_value(native_context& ctx, value v, std::string& out,
                  std::vector<const object_header*>& active, int depth);

void encode_record(native_context& ctx, object_header* o, std::string& out,
                   std::vector<const object_header*>& active, int depth) {
    if (ctx.code == nullptr || o->type_id >= ctx.code->structs.size()) {
        throw vm_error("json_encode: record type is missing", ctx.pc);
    }
    const struct_info& info = ctx.code->structs[o->type_id];
    out += '{';
    for (std::uint32_t i = 0; i < o->length; ++i) {
        if (i >= info.fields.size()) {
            throw vm_error("json_encode: record field is missing", ctx.pc);
        }
        if (i != 0) {
            out += ',';
        }
        escape_text(info.fields[i], out);
        out += ':';
        encode_value(ctx, record_data(o)[i], out, active, depth + 1);
    }
    out += '}';
}

void encode_value(native_context& ctx, value v, std::string& out,
                  std::vector<const object_header*>& active, int depth) {
    if (depth > json_max_depth) {
        throw vm_error("json_encode: nested too deeply", ctx.pc);
    }
    if (is_null(v)) {
        out += "null";
        return;
    }
    if (is_int(v)) {
        out += std::to_string(int_of(v));
        return;
    }
    if (is_real_value(v, ctx.h)) {
        double d = real_of_value(v, ctx.h, ctx.pc, "json_encode");
        if (!std::isfinite(d)) {
            throw vm_error("json_encode: non finite number", ctx.pc);
        }
        out += format_real(d);
        return;
    }
    object_header* o = ctx.h.object_of(v);
    if (o == nullptr) {
        throw vm_error("json_encode: unsupported value", ctx.pc);
    }
    if (o->kind == obj_kind::string) {
        escape_text(std::string(string_data(o), o->length), out);
        return;
    }
    if (o->kind != obj_kind::list && o->kind != obj_kind::map &&
        o->kind != obj_kind::record) {
        throw vm_error("json_encode: unsupported value", ctx.pc);
    }
    for (const object_header* seen : active) {
        if (seen == o) {
            throw vm_error("json_encode: cycle in value", ctx.pc);
        }
    }
    active.push_back(o);
    if (o->kind == obj_kind::list) {
        out += '[';
        for (std::uint32_t i = 0; i < o->length; ++i) {
            if (i != 0) {
                out += ',';
            }
            encode_value(ctx, list_data(o)[i], out, active, depth + 1);
        }
        out += ']';
    } else if (o->kind == obj_kind::record) {
        encode_record(ctx, o, out, active, depth + 1);
    } else {
        out += '{';
        const std::uint32_t pairs = o->length / 2;
        for (std::uint32_t i = 0; i < pairs; ++i) {
            value key = map_data(o)[2 * i];
            object_header* key_obj = ctx.h.object_of(key);
            if (key_obj == nullptr || key_obj->kind != obj_kind::string) {
                throw vm_error("json_encode: object keys must be strings",
                               ctx.pc);
            }
            if (i != 0) {
                out += ',';
            }
            escape_text(std::string(string_data(key_obj), key_obj->length),
                        out);
            out += ':';
            encode_value(ctx, map_data(o)[2 * i + 1], out, active, depth + 1);
        }
        out += '}';
    }
    active.pop_back();
}

value n_json_decode(native_context& ctx, const value* args, std::size_t) {
    std::string text = want_text(ctx, args[0], "json_decode");
    json_reader reader(ctx, text);
    return reader.parse();
}

value n_json_encode(native_context& ctx, const value* args, std::size_t) {
    std::string out;
    std::vector<const object_header*> active;
    encode_value(ctx, args[0], out, active, 0);
    return make_text(ctx, out);
}

} // namespace

const native_entry json_native_table[] = {
    {"json_decode", 1, n_json_decode},
    {"json_encode", 1, n_json_encode},
};

const std::size_t json_native_count =
    sizeof(json_native_table) / sizeof(json_native_table[0]);

} // namespace virex
