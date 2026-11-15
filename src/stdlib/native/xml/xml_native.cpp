#include "stdlib/native/xml/xml_native.h"

#include "stdlib/native/native_util.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace virex {

namespace {

using native::list;
using native::set_text;
using native::text;
using native::want_list;
using native::want_map;
using native::want_text;

constexpr int xml_max_depth = 128;

bool name_start(unsigned char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' ||
           c == ':' || c >= 0x80;
}

bool name_char(unsigned char c) {
    return name_start(c) || (c >= '0' && c <= '9') || c == '-' || c == '.';
}

bool starts_with(const std::string& source, std::size_t pos,
                 const char* literal) {
    const std::string needle(literal);
    return source.compare(pos, needle.size(), needle) == 0;
}

void validate_name(native_context& ctx, const std::string& name,
                   const char* what) {
    if (name.empty() || !name_start(static_cast<unsigned char>(name[0]))) {
        throw vm_error(std::string(what) + ": invalid xml name", ctx.pc);
    }
    for (char raw : name) {
        if (!name_char(static_cast<unsigned char>(raw))) {
            throw vm_error(std::string(what) + ": invalid xml name", ctx.pc);
        }
    }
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

value node_value(native_context& ctx, const std::string& name,
                 object_header* attrs, object_header* content) {
    object_header* node = ctx.h.alloc_map();
    set_text(ctx, node, "name", text(ctx, name));
    set_text(ctx, node, "attrs", make_obj(attrs));
    set_text(ctx, node, "content", make_obj(content));
    return make_obj(node);
}

class xml_reader {
public:
    xml_reader(native_context& ctx, const std::string& source)
        : ctx_(ctx), source_(source) {}

    value parse() {
        skip_misc();
        if (done()) {
            fail("expected a root element");
        }
        if (peek() != '<') {
            fail("expected a root element");
        }
        value root = parse_element();
        skip_misc();
        if (!done()) {
            fail("trailing content after the root element");
        }
        return root;
    }

private:
    [[noreturn]] void fail(const std::string& what) const {
        throw vm_error("xml_parse: " + what, ctx_.pc);
    }

    bool done() const { return pos_ >= source_.size(); }

    char peek() const { return source_[pos_]; }

    void skip_space() {
        while (!done() && (peek() == ' ' || peek() == '\t' ||
                           peek() == '\n' || peek() == '\r')) {
            ++pos_;
        }
    }

    void skip_comment() {
        const std::size_t end = source_.find("-->", pos_ + 4);
        if (end == std::string::npos) {
            fail("unterminated comment");
        }
        pos_ = end + 3;
    }

    void skip_instruction() {
        const std::size_t end = source_.find("?>", pos_ + 2);
        if (end == std::string::npos) {
            fail("unterminated processing instruction");
        }
        pos_ = end + 2;
    }

    void skip_doctype() {
        pos_ += 9;
        int brackets = 0;
        char quote = 0;
        while (!done()) {
            const char c = peek();
            if (quote != 0) {
                if (c == quote) {
                    quote = 0;
                }
            } else if (c == '"' || c == '\'') {
                quote = c;
            } else if (c == '[') {
                ++brackets;
            } else if (c == ']') {
                if (brackets > 0) {
                    --brackets;
                }
            } else if (c == '>' && brackets == 0) {
                ++pos_;
                return;
            }
            ++pos_;
        }
        fail("unterminated doctype");
    }

    void skip_misc() {
        while (true) {
            skip_space();
            if (starts_with(source_, pos_, "<!--")) {
                skip_comment();
                continue;
            }
            if (starts_with(source_, pos_, "<?")) {
                skip_instruction();
                continue;
            }
            if (starts_with(source_, pos_, "<!DOCTYPE")) {
                skip_doctype();
                continue;
            }
            break;
        }
    }

    std::string parse_name() {
        if (done() || !name_start(static_cast<unsigned char>(peek()))) {
            fail("expected an element or attribute name");
        }
        const std::size_t start = pos_;
        ++pos_;
        while (!done() && name_char(static_cast<unsigned char>(peek()))) {
            ++pos_;
        }
        return source_.substr(start, pos_ - start);
    }

    // expands the five named entities and numeric character references. line
    // endings are folded to a newline, and attribute values turn whitespace
    // into spaces, which is the normalization xml expects.
    std::string decode(const std::string& raw, bool attribute,
                       bool entities) const {
        std::string out;
        out.reserve(raw.size());
        for (std::size_t i = 0; i < raw.size(); ++i) {
            const char c = raw[i];
            if (c == '&' && entities) {
                const std::size_t semi = raw.find(';', i + 1);
                if (semi == std::string::npos) {
                    fail("unterminated entity");
                }
                const std::string entity = raw.substr(i + 1, semi - i - 1);
                i = semi;
                if (entity == "amp") {
                    out += '&';
                } else if (entity == "lt") {
                    out += '<';
                } else if (entity == "gt") {
                    out += '>';
                } else if (entity == "quot") {
                    out += '"';
                } else if (entity == "apos") {
                    out += '\'';
                } else if (!entity.empty() && entity[0] == '#') {
                    bool hex = entity.size() > 1 &&
                               (entity[1] == 'x' || entity[1] == 'X');
                    std::size_t at = hex ? 2 : 1;
                    if (at >= entity.size()) {
                        fail("empty character reference");
                    }
                    std::uint32_t cp = 0;
                    for (; at < entity.size(); ++at) {
                        const int digit = hex ? hex_digit(entity[at])
                                              : (entity[at] >= '0' &&
                                                         entity[at] <= '9'
                                                     ? entity[at] - '0'
                                                     : -1);
                        if (digit < 0 || digit >= (hex ? 16 : 10)) {
                            fail("bad character reference");
                        }
                        cp = cp * (hex ? 16U : 10U) +
                             static_cast<std::uint32_t>(digit);
                        if (cp > 0x10ffff) {
                            fail("character reference is out of range");
                        }
                    }
                    if (cp == 0 || (cp >= 0xd800 && cp <= 0xdfff)) {
                        fail("character reference is not a valid code point");
                    }
                    append_utf8(out, cp);
                } else {
                    fail("unknown entity: &" + entity + ";");
                }
                continue;
            }
            if (c == '\r') {
                if (i + 1 < raw.size() && raw[i + 1] == '\n') {
                    ++i;
                }
                out += attribute ? ' ' : '\n';
                continue;
            }
            if (c == '\n') {
                out += attribute ? ' ' : '\n';
                continue;
            }
            if (attribute && c == '\t') {
                out += ' ';
                continue;
            }
            out += c;
        }
        return out;
    }

    value parse_element() {
        ++pos_;
        if (!done() && peek() == '/') {
            fail("unexpected closing tag");
        }
        ++depth_;
        if (depth_ > xml_max_depth) {
            fail("nesting is too deep");
        }
        const std::string name = parse_name();
        object_header* attrs = ctx_.h.alloc_map();
        skip_space();
        while (!done() && peek() != '>' && peek() != '/') {
            const std::string key = parse_name();
            skip_space();
            if (done() || peek() != '=') {
                fail("expected = after an attribute name");
            }
            ++pos_;
            skip_space();
            if (done() || (peek() != '"' && peek() != '\'')) {
                fail("expected a quoted attribute value");
            }
            const char quote = peek();
            ++pos_;
            const std::size_t start = pos_;
            while (!done() && peek() != quote) {
                if (peek() == '<') {
                    fail("attribute value contains <");
                }
                ++pos_;
            }
            if (done()) {
                fail("unterminated attribute value");
            }
            const std::string raw = source_.substr(start, pos_ - start);
            ++pos_;
            const value key_value = text(ctx_, key);
            if (ctx_.h.map_has(attrs, key_value)) {
                fail("duplicate attribute: " + key);
            }
            ctx_.h.map_set(attrs, key_value, text(ctx_, decode(raw, true, true)));
            skip_space();
        }
        if (done()) {
            fail("unclosed start tag: " + name);
        }
        object_header* content = ctx_.h.alloc_list(0);
        if (starts_with(source_, pos_, "/>")) {
            pos_ += 2;
            --depth_;
            return node_value(ctx_, name, attrs, content);
        }
        if (peek() != '>') {
            fail("expected > after a start tag");
        }
        ++pos_;
        while (true) {
            if (done()) {
                fail("unclosed element: " + name);
            }
            if (starts_with(source_, pos_, "</")) {
                pos_ += 2;
                const std::string closing = parse_name();
                if (closing != name) {
                    fail("closing tag does not match " + name + ": " + closing);
                }
                skip_space();
                if (done() || peek() != '>') {
                    fail("expected > after a closing tag");
                }
                ++pos_;
                break;
            }
            if (starts_with(source_, pos_, "<!--")) {
                skip_comment();
                continue;
            }
            if (starts_with(source_, pos_, "<![CDATA[")) {
                pos_ += 9;
                const std::size_t end = source_.find("]]>", pos_);
                if (end == std::string::npos) {
                    fail("unterminated cdata section");
                }
                const std::string raw = source_.substr(pos_, end - pos_);
                pos_ = end + 3;
                const std::string decoded = decode(raw, false, false);
                if (!decoded.empty()) {
                    ctx_.h.list_push(content, text(ctx_, decoded));
                }
                continue;
            }
            if (starts_with(source_, pos_, "<?")) {
                skip_instruction();
                continue;
            }
            if (peek() == '<') {
                if (starts_with(source_, pos_, "<!")) {
                    fail("unexpected declaration inside an element");
                }
                ctx_.h.list_push(content, parse_element());
                continue;
            }
            const std::size_t start = pos_;
            while (!done() && peek() != '<') {
                ++pos_;
            }
            const std::string raw = source_.substr(start, pos_ - start);
            const std::string decoded = decode(raw, false, true);
            if (!decoded.empty()) {
                ctx_.h.list_push(content, text(ctx_, decoded));
            }
        }
        --depth_;
        return node_value(ctx_, name, attrs, content);
    }

    native_context& ctx_;
    const std::string& source_;
    std::size_t pos_ = 0;
    int depth_ = 0;
};

struct node_view {
    std::string name;
    object_header* attrs = nullptr;
    object_header* content = nullptr;
};

node_view read_node(native_context& ctx, value input, const char* what) {
    object_header* node = want_map(ctx, input, what);
    value name = null_value;
    if (!ctx.h.map_get(node, text(ctx, "name"), name)) {
        throw vm_error(std::string(what) + ": node is missing a name", ctx.pc);
    }
    node_view out;
    out.name = want_text(ctx, name, what);
    validate_name(ctx, out.name, what);
    value attrs = null_value;
    if (!ctx.h.map_get(node, text(ctx, "attrs"), attrs)) {
        throw vm_error(std::string(what) + ": node is missing attrs", ctx.pc);
    }
    out.attrs = want_map(ctx, attrs, what);
    value content = null_value;
    if (!ctx.h.map_get(node, text(ctx, "content"), content)) {
        throw vm_error(std::string(what) + ": node is missing content", ctx.pc);
    }
    out.content = want_list(ctx, content, what);
    return out;
}

std::string escape_text(const std::string& source, bool attribute) {
    std::string out;
    out.reserve(source.size());
    for (char c : source) {
        switch (c) {
        case '&':
            out += "&amp;";
            break;
        case '<':
            out += "&lt;";
            break;
        case '>':
            out += "&gt;";
            break;
        case '"':
            out += attribute ? "&quot;" : "\"";
            break;
        case '\'':
            out += attribute ? "&apos;" : "'";
            break;
        case '\t':
            out += attribute ? "&#9;" : "\t";
            break;
        case '\n':
            out += attribute ? "&#10;" : "\n";
            break;
        case '\r':
            out += attribute ? "&#13;" : "\r";
            break;
        default:
            out += c;
            break;
        }
    }
    return out;
}

std::string build_node(native_context& ctx, value input,
                       std::vector<object_header*>& active, int depth,
                       const char* what) {
    object_header* node = want_map(ctx, input, what);
    if (depth >= xml_max_depth) {
        throw vm_error(std::string(what) + ": nesting is too deep", ctx.pc);
    }
    for (object_header* seen : active) {
        if (seen == node) {
            throw vm_error(std::string(what) + ": node contains a cycle",
                           ctx.pc);
        }
    }
    active.push_back(node);
    const node_view view = read_node(ctx, input, what);

    std::string out = "<";
    out += view.name;
    const std::size_t pairs = view.attrs->length / 2;
    for (std::size_t i = 0; i < pairs; ++i) {
        const value key = map_data(view.attrs)[2 * i];
        const value item = map_data(view.attrs)[2 * i + 1];
        out += ' ';
        out += escape_text(want_text(ctx, key, what), true);
        out += "=\"";
        out += escape_text(want_text(ctx, item, what), true);
        out += '"';
    }
    if (view.content->length == 0) {
        out += "/>";
        active.pop_back();
        return out;
    }
    out += '>';
    for (std::uint32_t i = 0; i < view.content->length; ++i) {
        const value item = list_data(view.content)[i];
        object_header* object = ctx.h.object_of(item);
        if (object == nullptr) {
            throw vm_error(std::string(what) +
                               ": content must be text or nodes",
                           ctx.pc);
        }
        if (object->kind == obj_kind::string) {
            out += escape_text(
                std::string(string_data(object), object->length), false);
        } else if (object->kind == obj_kind::map) {
            out += build_node(ctx, item, active, depth + 1, what);
        } else {
            throw vm_error(std::string(what) +
                               ": content must be text or nodes",
                           ctx.pc);
        }
    }
    out += "</";
    out += view.name;
    out += '>';
    active.pop_back();
    return out;
}

void collect_matches(native_context& ctx, object_header* content,
                     const std::string& name,
                     std::vector<object_header*>& active, int depth,
                     std::vector<value>& out) {
    for (std::uint32_t i = 0; i < content->length; ++i) {
        const value item = list_data(content)[i];
        object_header* object = ctx.h.object_of(item);
        if (object == nullptr || object->kind != obj_kind::map) {
            continue;
        }
        if (depth >= xml_max_depth) {
            throw vm_error("xml_find: nesting is too deep", ctx.pc);
        }
        for (object_header* seen : active) {
            if (seen == object) {
                throw vm_error("xml_find: node contains a cycle", ctx.pc);
            }
        }
        active.push_back(object);
        const node_view view = read_node(ctx, item, "xml_find");
        if (view.name == name) {
            out.push_back(item);
        }
        collect_matches(ctx, view.content, name, active, depth + 1, out);
        active.pop_back();
    }
}

value n_parse(native_context& ctx, const value* args, std::size_t) {
    const std::string source = want_text(ctx, args[0], "xml_parse");
    xml_reader reader(ctx, source);
    return reader.parse();
}

value n_element(native_context& ctx, const value* args, std::size_t argc) {
    const std::string name = want_text(ctx, args[0], "xml_element");
    validate_name(ctx, name, "xml_element");

    object_header* attrs = ctx.h.alloc_map();
    if (argc > 1 && args[1] != null_value) {
        object_header* source = want_map(ctx, args[1], "xml_element");
        const std::size_t pairs = source->length / 2;
        for (std::size_t i = 0; i < pairs; ++i) {
            const value key = map_data(source)[2 * i];
            const value item = map_data(source)[2 * i + 1];
            want_text(ctx, key, "xml_element");
            want_text(ctx, item, "xml_element");
            ctx.h.map_set(attrs, key, item);
        }
    }

    object_header* content = ctx.h.alloc_list(0);
    if (argc > 2 && args[2] != null_value) {
        object_header* source = want_list(ctx, args[2], "xml_element");
        for (std::uint32_t i = 0; i < source->length; ++i) {
            const value item = list_data(source)[i];
            object_header* object = ctx.h.object_of(item);
            if (object != nullptr && object->kind == obj_kind::string) {
                ctx.h.list_push(content, item);
            } else if (object != nullptr && object->kind == obj_kind::map) {
                read_node(ctx, item, "xml_element");
                ctx.h.list_push(content, item);
            } else {
                throw vm_error(
                    "xml_element: content must be text or nodes", ctx.pc);
            }
        }
    }
    return node_value(ctx, name, attrs, content);
}

value n_name(native_context& ctx, const value* args, std::size_t) {
    object_header* node = want_map(ctx, args[0], "xml_name");
    value name = null_value;
    if (!ctx.h.map_get(node, text(ctx, "name"), name)) {
        throw vm_error("xml_name: node is missing a name", ctx.pc);
    }
    return text(ctx, want_text(ctx, name, "xml_name"));
}

value n_attr(native_context& ctx, const value* args, std::size_t argc) {
    const node_view view = read_node(ctx, args[0], "xml_attr");
    const std::string key = want_text(ctx, args[1], "xml_attr");
    value found = null_value;
    if (ctx.h.map_get(view.attrs, text(ctx, key), found)) {
        return found;
    }
    if (argc > 2) {
        return args[2];
    }
    return null_value;
}

value n_text(native_context& ctx, const value* args, std::size_t) {
    const node_view view = read_node(ctx, args[0], "xml_text");
    std::string out;
    for (std::uint32_t i = 0; i < view.content->length; ++i) {
        object_header* object = ctx.h.object_of(list_data(view.content)[i]);
        if (object != nullptr && object->kind == obj_kind::string) {
            out.append(string_data(object), object->length);
        }
    }
    return text(ctx, out);
}

value n_children(native_context& ctx, const value* args, std::size_t) {
    const node_view view = read_node(ctx, args[0], "xml_children");
    std::vector<value> out;
    for (std::uint32_t i = 0; i < view.content->length; ++i) {
        const value item = list_data(view.content)[i];
        object_header* object = ctx.h.object_of(item);
        if (object != nullptr && object->kind == obj_kind::map) {
            out.push_back(item);
        }
    }
    return list(ctx, out);
}

value n_find(native_context& ctx, const value* args, std::size_t) {
    const node_view view = read_node(ctx, args[0], "xml_find");
    const std::string name = want_text(ctx, args[1], "xml_find");
    std::vector<value> out;
    std::vector<object_header*> active;
    active.push_back(ctx.h.object_of(args[0]));
    collect_matches(ctx, view.content, name, active, 0, out);
    return list(ctx, out);
}

value n_build(native_context& ctx, const value* args, std::size_t) {
    std::vector<object_header*> active;
    return text(ctx, build_node(ctx, args[0], active, 0, "xml_build"));
}

} // namespace

const native_entry xml_native_table[] = {
    {"xml_parse", 1, n_parse},
    {"xml_element", 1, n_element, 1, 3},
    {"xml_name", 1, n_name},
    {"xml_attr", 2, n_attr, 2, 3},
    {"xml_text", 1, n_text},
    {"xml_children", 1, n_children},
    {"xml_find", 2, n_find},
    {"xml_build", 1, n_build},
};

const std::size_t xml_native_count =
    sizeof(xml_native_table) / sizeof(xml_native_table[0]);

} // namespace virex
