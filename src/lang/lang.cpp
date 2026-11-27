#include "lang/lang.h"

#include "bytecode/assembler.h"
#include "common/error.h"
#include "lang/module.h"
#include "stdlib/native/native.h"
#include "types/type_descriptor.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <sstream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>
namespace virex {

namespace {

enum class tk { end, number, string, ident, punct, interp_open, interp_close };

struct token {
    tk kind = tk::end;
    std::string text;
    std::int64_t number = 0;
    double real = 0.0;
    bool is_real = false;
    std::size_t line = 1;
    std::size_t column = 1;
};

const char* token_name(tk k) {
    switch (k) {
    case tk::end: return "end of input";
    case tk::number: return "number";
    case tk::string: return "string";
    case tk::ident: return "name";
    case tk::punct: return "symbol";
    case tk::interp_open: return "interpolation start";
    case tk::interp_close: return "interpolation end";
    }
    return "token";
}

// interpolation recurses into the expression between ${ and }, so keep the
// line and column in the signature instead of resetting them for the fragment
std::vector<token> lex_from(const std::string& src, std::size_t line,
                            std::size_t col);

std::vector<token> lex(const std::string& src) {
    return lex_from(src, 1, 1);
}

std::vector<token> lex_from(const std::string& src, std::size_t line,
                            std::size_t col) {
    std::vector<token> out;
    std::size_t i = 0;

    auto advance = [&]() {
        if (src[i] == '\n') {
            ++line;
            col = 1;
        } else {
            ++col;
        }
        ++i;
    };

    while (i < src.size()) {
        unsigned char c = static_cast<unsigned char>(src[i]);
        if (std::isspace(c)) {
            advance();
            continue;
        }
        if (c == '#' || (c == '/' && i + 1 < src.size() && src[i + 1] == '/')) {
            while (i < src.size() && src[i] != '\n') {
                advance();
            }
            continue;
        }

        token t;
        t.line = line;
        t.column = col;

        if (std::isdigit(c)) {
            std::size_t start = i;
            bool is_real = false;
            if (c == '0' && i + 1 < src.size() &&
                (src[i + 1] == 'x' || src[i + 1] == 'X')) {
                advance();
                advance();
                std::size_t digits = i;
                while (i < src.size() && std::isxdigit(static_cast<unsigned char>(src[i]))) {
                    advance();
                }
                if (i == digits) {
                    throw lang_error("bad hex literal", t.line, t.column);
                }
            } else {
                while (i < src.size() && std::isdigit(static_cast<unsigned char>(src[i]))) {
                    advance();
                }
                // a dot or exponent turns the run into a real literal
                if (i + 1 < src.size() && src[i] == '.' &&
                    std::isdigit(static_cast<unsigned char>(src[i + 1]))) {
                    is_real = true;
                    advance();
                    while (i < src.size() && std::isdigit(static_cast<unsigned char>(src[i]))) {
                        advance();
                    }
                }
                if (i < src.size() && (src[i] == 'e' || src[i] == 'E')) {
                    advance();
                    if (i < src.size() && (src[i] == '+' || src[i] == '-')) {
                        advance();
                    }
                    std::size_t digits = i;
                    while (i < src.size() && std::isdigit(static_cast<unsigned char>(src[i]))) {
                        advance();
                    }
                    if (i == digits) {
                        throw lang_error("bad real exponent", t.line, t.column);
                    }
                    is_real = true;
                }
            }
            std::string text = src.substr(start, i - start);
            if (is_real) {
                errno = 0;
                char* stop = nullptr;
                double d = std::strtod(text.c_str(), &stop);
                if (errno == ERANGE || stop == nullptr || *stop != '\0' ||
                    !std::isfinite(d)) {
                    throw lang_error("real literal out of range", t.line, t.column);
                }
                t.kind = tk::number;
                t.is_real = true;
                t.real = d;
                t.text = text;
                out.push_back(std::move(t));
                continue;
            }
            errno = 0;
            char* stop = nullptr;
            long long v = std::strtoll(text.c_str(), &stop, 0);
            if (errno == ERANGE || stop == nullptr || *stop != '\0') {
                throw lang_error("integer literal out of range", t.line, t.column);
            }
            // the ceiling is two to the sixty second, one bit below int64, so
            // negating any accepted literal still fits
            const long long limit = (1ll << 62) - 1;
            if (v > limit || v < -limit) {
                throw lang_error("integer literal out of range", t.line, t.column);
            }
            t.kind = tk::number;
            t.number = static_cast<std::int64_t>(v);
            t.text = text;
            out.push_back(std::move(t));
            continue;
        }

        if (c == '"') {
            advance();
            std::string text;
            bool closed = false;
            while (i < src.size()) {
                char ch = src[i];
                // ${...} ends the literal chunk and hands the inside back to
                // the lexer, so nested strings, maps and calls all work
                if (ch == '$' && i + 1 < src.size() && src[i + 1] == '{') {
                    token chunk;
                    chunk.kind = tk::string;
                    chunk.line = t.line;
                    chunk.column = t.column;
                    chunk.text = text;
                    out.push_back(std::move(chunk));

                    token open;
                    open.kind = tk::interp_open;
                    open.text = ">${";
                    open.line = line;
                    open.column = col;
                    out.push_back(std::move(open));
                    advance();
                    advance();

                    const std::size_t expr_start = i;
                    int braces = 1;
                    while (i < src.size() && braces > 0) {
                        const char inside = src[i];
                        if (inside == '"') {
                            advance();
                            while (i < src.size() && src[i] != '"') {
                                if (src[i] == '\\' && i + 1 < src.size()) {
                                    advance();
                                }
                                advance();
                            }
                            if (i < src.size()) {
                                advance();
                            }
                            continue;
                        }
                        if (inside == '{') {
                            ++braces;
                            advance();
                            continue;
                        }
                        if (inside == '}') {
                            --braces;
                            if (braces == 0) {
                                break;
                            }
                            advance();
                            continue;
                        }
                        advance();
                    }
                    if (braces != 0) {
                        throw lang_error("unterminated interpolation",
                                         t.line, t.column);
                    }
                    std::vector<token> inner =
                        lex_from(src.substr(expr_start, i - expr_start), line,
                                 col);
                    // drop the synthetic end token and shift fragment positions
                    // onto the enclosing source line
                    if (!inner.empty() && inner.back().kind == tk::end) {
                        inner.pop_back();
                    }
                    for (token& frag : inner) {
                        if (frag.line == 1) {
                            frag.column += col - 1;
                        }
                        frag.line += line - 1;
                        out.push_back(std::move(frag));
                    }

                    token close;
                    close.kind = tk::interp_close;
                    close.text = "}>";
                    close.line = line;
                    close.column = col;
                    out.push_back(std::move(close));
                    advance();
                    text.clear();
                    continue;
                }
                if (ch == '"') {
                    advance();
                    closed = true;
                    break;
                }
                if (ch == '\n') {
                    break;
                }
                if (ch != '\\') {
                    text.push_back(ch);
                    advance();
                    continue;
                }
                advance();
                if (i >= src.size()) {
                    break;
                }
                char e = src[i];
                advance();
                switch (e) {
                case 'n': text.push_back('\n'); break;
                case 'r': text.push_back('\r'); break;
                case 't': text.push_back('\t'); break;
                case '0': text.push_back('\0'); break;
                case '\\': text.push_back('\\'); break;
                case '"': text.push_back('"'); break;
                case '$': text.push_back('$'); break;
                case 'x': {
                    // hex escapes are two digits into one byte, so nothing
                    // above latin-1 can be written this way
                    if (i + 1 >= src.size()) {
                        throw lang_error("short hex escape", line, col);
                    }
                    auto digit = [](char h) -> int {
                        if (h >= '0' && h <= '9') return h - '0';
                        if (h >= 'a' && h <= 'f') return h - 'a' + 10;
                        if (h >= 'A' && h <= 'F') return h - 'A' + 10;
                        return -1;
                    };
                    int hi = digit(src[i]);
                    int lo = digit(src[i + 1]);
                    if (hi < 0 || lo < 0) {
                        throw lang_error("bad hex escape", line, col);
                    }
                    text.push_back(static_cast<char>((hi << 4) | lo));
                    advance();
                    advance();
                    break;
                }
                default:
                    throw lang_error("bad string escape", line, col);
                }
            }
            if (!closed) {
                throw lang_error("unterminated string", t.line, t.column);
            }
            t.kind = tk::string;
            t.text = std::move(text);
            out.push_back(std::move(t));
            continue;
        }

        if (std::isalpha(c) || c == '_') {
            std::size_t start = i;
            while (i < src.size() &&
                   (std::isalnum(static_cast<unsigned char>(src[i])) || src[i] == '_')) {
                advance();
            }
            t.kind = tk::ident;
            t.text = src.substr(start, i - start);
            out.push_back(std::move(t));
            continue;
        }

        // three character operators are tried before pairs, otherwise <<=
        // would lex as two shifts and a stray equals
        static const char* three[] = {
            "<<=", ">>=", "?" "?=", "&&=", "||=",
        };
        bool matched = false;
        if (i + 2 < src.size()) {
            std::string triple = src.substr(i, 3);
            for (const char* p : three) {
                if (triple == p) {
                    t.kind = tk::punct;
                    t.text = triple;
                    advance();
                    advance();
                    advance();
                    out.push_back(std::move(t));
                    matched = true;
                    break;
                }
            }
        }
        if (matched) {
            continue;
        }

        static const char* two[] = {
            "==", "!=", "<=", ">=", "&&", "||", "++", "--", "+=", "-=",
            "*=", "/=", "%=", "<<", ">>", "&=", "|=", "^=", "??", "..",
        };
        if (i + 1 < src.size()) {
            std::string pair = src.substr(i, 2);
            for (const char* p : two) {
                if (pair == p) {
                    t.kind = tk::punct;
                    t.text = pair;
                    advance();
                    advance();
                    out.push_back(std::move(t));
                    matched = true;
                    break;
                }
            }
        }
        if (matched) {
            continue;
        }

        // whatever survived the two tables is a one character symbol; a
        // printable character missing from this list ends the lexer's patience
        if (std::string("{}()[];,=+-*/%!<>&|^?:~.").find(static_cast<char>(c)) !=
            std::string::npos) {
            t.kind = tk::punct;
            t.text = std::string(1, static_cast<char>(c));
            advance();
            out.push_back(std::move(t));
            continue;
        }

        throw lang_error("unexpected character", line, col);
    }

    token end;
    end.kind = tk::end;
    end.line = line;
    end.column = col;
    out.push_back(end);
    return out;
}

// every byte outside printable ascii becomes a hex escape, which keeps the
// assembler's line reader from meeting a raw newline
std::string escape_string(const std::string& s) {
    std::string out = "\"";
    for (unsigned char c : s) {
        switch (c) {
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        case '\\': out += "\\\\"; break;
        case '"': out += "\\\""; break;
        default:
            if (c < 32 || c > 126) {
                char buf[8];
                std::snprintf(buf, sizeof(buf), "\\x%02x", c);
                out += buf;
            } else {
                out.push_back(static_cast<char>(c));
            }
        }
    }
    out += '"';
    return out;
}

struct fn_out {
    std::string name;
    std::uint16_t arity = 0;
    std::uint16_t min_arity = 0;
    std::uint16_t locals = 0;
    std::string body;
    // encoded descriptors, parallel to the parameter slots. the receiver of a
    // method is slot zero and usually has no annotation.
    std::vector<std::string> param_types;
    // empty when the function declares no return annotation.
    std::string return_type;
};

// one record type declared in this module. fields are in declaration order and
// methods map a member name to the mangled function that implements it.
struct type_out {
    std::string name;
    std::vector<std::string> fields;
    // encoded descriptor per field, parallel to fields. empty means any.
    std::vector<std::string> field_types;
    std::vector<std::pair<std::string, std::string>> methods;
    // interface names from an implements clause
    std::vector<std::string> implements;
    std::size_t line = 1;
    std::size_t column = 1;
    bool declared = false;
};

// one method promised by an interface declaration. the implicit receiver is
// the first parameter, so arity matches the compiled record method directly.
struct iface_method_out {
    std::string name;
    std::uint16_t arity = 0;
    std::vector<std::string> param_types;
    std::string return_type;
};

struct iface_out {
    std::string name;
    std::vector<iface_method_out> methods;
    bool declared = false;
};

// one builtin that can be turned into a callable value. the thunk is a tiny
// bytecode function that loads its arguments and runs the same opcode a direct
// call would have emitted.
struct builtin_value_info {
    std::uint16_t arity = 0;
    const char* op = nullptr;
    bool push_null = false;
};

const std::unordered_map<std::string, builtin_value_info>& builtin_value_table() {
    static const std::unordered_map<std::string, builtin_value_info> table = {
        {"print", {1, "print", true}},
        {"println", {1, "print", true}},
        {"len", {1, "len", false}},
        {"push", {2, "list_push", false}},
        {"pop", {1, "list_pop", false}},
        {"insert", {3, "list_insert", false}},
        {"remove", {2, "list_remove", false}},
        {"map", {0, "new_map", false}},
        {"get", {2, "map_get", false}},
        {"set", {3, "map_set", false}},
        {"has", {2, "map_has", false}},
        {"del", {2, "map_delete", false}},
        {"maplen", {1, "map_len", false}},
        {"keys", {1, "map_keys", false}},
        {"values", {1, "map_values", false}},
        {"clear", {1, "map_clear", false}},
        {"getor", {3, "map_get_or", false}},
        {"upper", {1, "str_upper", false}},
        {"lower", {1, "str_lower", false}},
        {"trim", {1, "str_trim", false}},
        {"starts", {2, "str_starts", false}},
        {"ends", {2, "str_ends", false}},
        {"contains", {2, "str_contains", false}},
        {"replace", {3, "str_replace", false}},
        {"repeat", {2, "str_repeat", false}},
        {"chr", {1, "chr", false}},
        {"ord", {1, "ord", false}},
        {"str", {1, "to_string", false}},
        {"int", {1, "to_int", false}},
        {"float", {1, "to_real", false}},
        {"sqrt", {1, "sqrt", false}},
        {"pow", {2, "pow", false}},
        {"abs", {1, "abs", false}},
        {"min", {2, "min", false}},
        {"max", {2, "max", false}},
        {"floor", {1, "floor", false}},
        {"ceil", {1, "ceil", false}},
        {"round", {1, "round", false}},
        {"slice", {3, "str_slice", false}},
        {"find", {2, "str_find", false}},
        {"assert", {1, "assert", false}},
        {"gc", {0, "gc", true}},
    };
    return table;
}

const builtin_value_info* builtin_value_info_for(const std::string& name) {
    const auto& table = builtin_value_table();
    auto it = table.find(name);
    return it == table.end() ? nullptr : &it->second;
}

class parser {
public:
    // where a name lives: a slot in this frame, a global, or a value captured
    // from an enclosing function.
    struct var_ref {
        enum class where { local, global, capture } at = where::local;
        std::uint16_t index = 0;
        // true when the slot (or captured slot) holds a heap cell instead of
        // the value itself. loads dereference it and stores write through it.
        bool via_cell = false;
    };

    // one active loop. name is empty unless the loop was labelled, and a break
    // or continue may select it by name from any depth.
    struct loop_scope {
        std::string break_label;
        std::string continue_label;
        std::size_t try_depth = 0;
        std::string name;
    };

    // one link in an assignment target such as xs[i].point.name. plain
    // variables have no links at all.
    struct place_step {
        bool field = false;
        std::string name;
        std::uint16_t index = 0;
    };

    // one syntactic defer. the callee and arguments are evaluated at the defer
    // statement and parked in plain frame slots, then called from the generated
    // cleanup blocks in reverse order. flag keeps conditional defers honest.
    struct defer_call {
        std::uint16_t flag = 0;
        std::uint16_t target = 0;
        std::string member;
        std::vector<std::uint16_t> args;
    };

    parser(std::vector<token> toks, module_unit& unit,
           const module_compile_context& context)
        : toks_(std::move(toks)),
          unit_(unit),
          source_name_(context.source_name),
          module_name_(context.module_name),
          function_prefix_(context.prefix),
          global_base_(context.global_base),
          lenient_types_(context.lenient_types),
          require_main_(context.require_main) {
        for (const auto& entry : context.visible_functions) {
            visible_functions_[entry.first] = entry.second;
        }
        for (const auto& entry : context.visible_types) {
            visible_types_[entry.first] = entry.second;
        }
        for (const auto& iface : context.visible_interfaces) {
            interfaces_[iface.name] = iface_out{};
            interfaces_[iface.name].name = iface.name;
            for (const auto& m : iface.methods) {
                interfaces_[iface.name].methods.push_back(
                    iface_method_out{m.name, m.arity, m.param_types,
                                     m.return_type});
            }
            visible_interfaces_[iface.name] = true;
        }
        scan_type_names();
        scan_interfaces();
        scan_types();
        scan_declarations();
        scan_globals();
        if (has_globals_) {
            init_body_ = std::make_unique<std::ostringstream>();
        }
    }

    void compile() {
        while (peek().kind != tk::end) {
            if (is_ident("fn")) {
                parse_function();
            } else if (is_ident("type")) {
                parse_type();
            } else if (is_ident("interface")) {
                parse_interface();
            } else if (is_ident("var")) {
                parse_global();
            } else if (is_ident("import")) {
                skip_import();
            } else if (is_ident("extern")) {
                parse_extern_function();
            } else {
                fail("expected fn, type, interface, var, extern, or import", peek());
            }
        }

        validate_interfaces();

        auto main_it = local_functions_.find("main");
        if (main_it != local_functions_.end()) {
            unit_.main_function = main_it->second;
        }
        if (require_main_ && unit_.main_function.empty()) {
            throw lang_error("missing main function", 1, 1);
        }

        unit_.module_name = module_name_;
        unit_.prefix = function_prefix_;
        unit_.source_name = source_name_;
        unit_.has_globals = has_globals_;
        unit_.global_count = global_count_;
        unit_.init_name = init_name();
        unit_.init_body = init_body_ ? init_body_->str() : std::string();
        unit_.functions.clear();
        for (const auto& f : funcs_) {
            unit_.functions.push_back(
                module_unit::function{f.name, f.arity, f.min_arity, f.locals,
                                      f.body});
        }

        std::vector<const type_out*> ordered;
        ordered.reserve(local_types_.size());
        for (const auto& entry : local_types_) {
            ordered.push_back(&entry.second);
        }
        std::sort(ordered.begin(), ordered.end(),
                  [](const type_out* a, const type_out* b) {
                      return a->name < b->name;
                  });
        unit_.types.clear();
        for (const type_out* t : ordered) {
            unit_.types.push_back(module_unit::type_decl{
                t->name, t->fields, t->field_types, t->methods,
                t->implements});
        }

        std::vector<const iface_out*> iface_ordered;
        for (const auto& entry : interfaces_) {
            if (interface_declared_[entry.first] && entry.second.declared) {
                iface_ordered.push_back(&entry.second);
            }
        }
        std::sort(iface_ordered.begin(), iface_ordered.end(),
                  [](const iface_out* a, const iface_out* b) {
                      return a->name < b->name;
                  });
        unit_.interfaces.clear();
        for (const iface_out* iface : iface_ordered) {
            interface_decl decl;
            decl.name = iface->name;
            for (const auto& m : iface->methods) {
                interface_method_decl out;
                out.name = m.name;
                out.arity = m.arity;
                out.param_types = m.param_types;
                out.return_type = m.return_type;
                decl.methods.push_back(std::move(out));
            }
            unit_.interfaces.push_back(std::move(decl));
        }
    }

private:
    std::string mangle(const std::string& name) const {
        return function_prefix_.empty() ? name : function_prefix_ + "__" + name;
    }

    bool function_name_taken(const std::string& name) const {
        return std::any_of(funcs_.begin(), funcs_.end(),
                           [&](const fn_out& f) { return f.name == name; });
    }

    // build a hidden function that forwards its arguments to one opcode. this
    // is what makes builtins and registered natives usable as values without
    // teaching the vm about yet another object kind.
    std::string make_thunk(const std::string& key, const std::string& base,
                           std::uint16_t arity, const std::string& op,
                           bool push_null) {
        auto seen = value_thunks_.find(key);
        if (seen != value_thunks_.end()) {
            return seen->second;
        }
        std::string local = "__vx_thunk_" + sanitize(base);
        std::string name = mangle(local);
        // two modules can both ask for builtin_len, so the second thunk gets a
        // counter on the end of its name
        while (function_name_taken(name)) {
            name = mangle(local + "_" + std::to_string(++thunk_id_));
        }
        std::ostringstream body;
        for (std::uint16_t i = 0; i < arity; ++i) {
            body << "    load_local " << i << "\n";
        }
        body << "    " << op << "\n";
        if (push_null) {
            body << "    push_null\n";
        }
        body << "    ret\n";
        fn_out f;
        f.name = name;
        f.arity = arity;
        f.min_arity = arity;
        f.locals = 0;
        f.body = body.str();
        funcs_.push_back(std::move(f));
        value_thunks_[key] = name;
        return name;
    }

    std::string builtin_target(const std::string& name,
                               const builtin_value_info& info) {
        return make_thunk("i:" + name, "builtin_" + name, info.arity,
                          info.op, info.push_null);
    }

    std::string native_target(const native_entry& entry) {
        std::string name = entry.name;
        return make_thunk("n:" + name, "native_" + name,
                          static_cast<std::uint16_t>(entry.arity),
                          "call_native " + escape_string(name) + " " +
                              std::to_string(entry.arity),
                          false);
    }

    std::string label_prefix() const {
        return function_prefix_.empty() ? std::string()
                                        : function_prefix_ + "__";
    }

    std::string init_name() const {
        return function_prefix_.empty() ? "__vx_init"
                                        : function_prefix_ + "__init";
    }

    // collect function names before parsing so calls may point forward and
    // cross into imported modules
    void scan_declarations() {
        int depth = 0;
        for (std::size_t i = 0; i + 1 < toks_.size(); ++i) {
            const token& t = toks_[i];
            if (t.kind == tk::punct && t.text == "{") {
                ++depth;
                continue;
            }
            if (t.kind == tk::punct && t.text == "}") {
                if (depth > 0) {
                    --depth;
                }
                continue;
            }
            if (depth != 0 || t.kind != tk::ident) {
                continue;
            }
            if (t.text == "fn" && toks_[i + 1].kind == tk::ident) {
                // fn Type.method is a method, not a global function symbol
                if (i + 2 < toks_.size() && toks_[i + 2].kind == tk::punct &&
                    toks_[i + 2].text == ".") {
                    continue;
                }
                local_functions_[toks_[i + 1].text] = mangle(toks_[i + 1].text);
            } else if (t.text == "extern" && i + 2 < toks_.size() &&
                       toks_[i + 1].kind == tk::ident && toks_[i + 1].text == "fn" &&
                       toks_[i + 2].kind == tk::ident) {
                // extern fn name(...); - declare as extern/native call target
                const std::string& ename = toks_[i + 2].text;
                if (extern_functions_.count(ename) == 0) {
                    extern_functions_[ename] = 0;
                }
                if (local_functions_.count(ename) == 0) {
                    local_functions_[ename] = mangle(ename);
                }
            }
        }
    }

    // translate a source type name into its wire descriptor. builtins resolve
    // directly, a local record gets this module's mangling, an imported record
    // keeps its qualified name, and an interface carries its method promises.
    bool type_descriptor_for(const std::string& name, bool optional,
                             std::string& out) const {
        types::descriptor d;
        if (types::builtin_type(name, d)) {
            d.optional = optional;
            out = d.encode();
            return true;
        }
        auto local = local_types_.find(name);
        if (local != local_types_.end()) {
            out = types::record_descriptor(local->second.name);
            if (optional) out.push_back('?');
            return true;
        }
        auto imported = visible_types_.find(name);
        if (imported != visible_types_.end()) {
            out = types::record_descriptor(imported->second);
            if (optional) out.push_back('?');
            return true;
        }
        auto iface = interfaces_.find(name);
        if (iface != interfaces_.end()) {
            std::vector<types::method_requirement> methods;
            for (const auto& m : iface->second.methods) {
                methods.push_back({m.name, m.arity});
            }
            types::descriptor encoded;
            encoded.kind = types::category::interface;
            encoded.name = iface->second.name;
            encoded.methods = std::move(methods);
            encoded.optional = optional;
            out = encoded.encode();
            return true;
        }
        return false;
    }

    // a field or parameter annotation is a name plus an optional '?' suffix.
    // the placeholder for "no annotation" stays empty so the runtime can skip
    // the check entirely instead of comparing against any.
    std::string annotation() {
        if (peek().kind != tk::ident) {
            fail("expected a type name", peek());
        }
        const token& name = peek();
        take();
        bool optional = false;
        if (peek().kind == tk::punct && peek().text == "?") {
            optional = true;
            take();
        }
        std::string out;
        if (!type_descriptor_for(name.text, optional, out)) {
            if (lenient_types_) {
                // an editor buffer can reference a type provided by an import
                // the server has not resolved. leave the boundary unchecked.
                return std::string();
            }
            fail("unknown type: " + name.text, name);
        }
        return out;
    }

    // reserve every record name first, then fill field lists. a record may
    // therefore mention a type declared later in the same module.
    // reserve every record name first, then fill field lists. a record may
    // therefore mention a type declared later in the same module.
    void scan_type_names() {
        int reserve_depth = 0;
        for (std::size_t i = 0; i + 1 < toks_.size(); ++i) {
            const token& t = toks_[i];
            if (t.kind == tk::punct && t.text == "{") {
                ++reserve_depth;
                continue;
            }
            if (t.kind == tk::punct && t.text == "}") {
                if (reserve_depth > 0) {
                    --reserve_depth;
                }
                continue;
            }
            if (reserve_depth != 0) {
                continue;
            }
            if (t.kind == tk::ident && t.text == "type" &&
                toks_[i + 1].kind == tk::ident &&
                local_types_.count(toks_[i + 1].text) == 0) {
                type_out info;
                info.name = mangle(toks_[i + 1].text);
                local_types_[toks_[i + 1].text] = std::move(info);
            }
        }
    }

    void scan_types() {
        int depth = 0;
        for (std::size_t i = 0; i + 1 < toks_.size(); ++i) {
            const token& t = toks_[i];
            if (t.kind == tk::punct && t.text == "{") {
                ++depth;
                continue;
            }
            if (t.kind == tk::punct && t.text == "}") {
                if (depth > 0) {
                    --depth;
                }
                continue;
            }
            if (depth != 0 || t.kind != tk::ident || t.text != "type" ||
                toks_[i + 1].kind != tk::ident) {
                continue;
            }
            auto found = local_types_.find(toks_[i + 1].text);
            if (found == local_types_.end()) {
                continue;
            }
            type_out& info = found->second;
            info.fields.clear();
            info.field_types.clear();
            info.implements.clear();
            std::size_t at = i + 2;
            if (at < toks_.size() && toks_[at].kind == tk::ident &&
                toks_[at].text == "implements") {
                ++at;
                while (at < toks_.size()) {
                    if (toks_[at].kind != tk::ident) {
                        break;
                    }
                    info.implements.push_back(toks_[at].text);
                    ++at;
                    if (at < toks_.size() && toks_[at].kind == tk::punct &&
                        toks_[at].text == ",") {
                        ++at;
                        continue;
                    }
                    break;
                }
            }
            if (at >= toks_.size() || toks_[at].kind != tk::punct ||
                toks_[at].text != "{") {
                continue;
            }
            int nesting = 0;
            for (++at; at < toks_.size(); ++at) {
                const token& f = toks_[at];
                if (f.kind == tk::punct && f.text == "{") {
                    ++nesting;
                    continue;
                }
                if (f.kind == tk::punct && f.text == "}") {
                    if (nesting == 0) {
                        break;
                    }
                    --nesting;
                    continue;
                }
                if (nesting != 0 || f.kind != tk::ident) {
                    continue;
                }
                if (at + 1 < toks_.size() && toks_[at + 1].kind == tk::punct &&
                    toks_[at + 1].text == ":") {
                    info.fields.push_back(f.text);
                    ++at; // consume ':'
                    if (at + 1 >= toks_.size() || toks_[at + 1].kind != tk::ident) {
                        continue;
                    }
                    std::string descriptor;
                    if (type_descriptor_for(toks_[at + 1].text, false,
                                            descriptor)) {
                        ++at; // consume type name
                        if (at + 1 < toks_.size() &&
                            toks_[at + 1].kind == tk::punct &&
                            toks_[at + 1].text == "?") {
                            descriptor.push_back('?');
                            ++at;
                        }
                        info.field_types.push_back(std::move(descriptor));
                    } else {
                        info.field_types.push_back(std::string());
                    }
                } else {
                    info.fields.push_back(f.text);
                    info.field_types.push_back(std::string());
                }
            }
        }
    }

    // interface declarations are compile time metadata. scanning them before
    // bodies lets an annotation name an interface declared further down.
    void scan_interfaces() {
        int depth = 0;
        for (std::size_t i = 0; i + 1 < toks_.size(); ++i) {
            const token& t = toks_[i];
            if (t.kind == tk::punct && t.text == "{") {
                ++depth;
                continue;
            }
            if (t.kind == tk::punct && t.text == "}") {
                if (depth > 0) {
                    --depth;
                }
                continue;
            }
            if (depth != 0 || t.kind != tk::ident || t.text != "interface" ||
                toks_[i + 1].kind != tk::ident) {
                continue;
            }
            const std::string name = toks_[i + 1].text;
            if (interface_declared_[name]) {
                continue;
            }
            std::size_t at = i + 2;
            if (at >= toks_.size() || toks_[at].kind != tk::punct ||
                toks_[at].text != "{") {
                continue;
            }
            iface_out info;
            info.name = name;
            int nesting = 0;
            bool fail_scan = false;
            for (++at; at < toks_.size(); ++at) {
                const token& f = toks_[at];
                if (f.kind == tk::punct && f.text == "{") {
                    ++nesting;
                    continue;
                }
                if (f.kind == tk::punct && f.text == "}") {
                    if (nesting == 0) {
                        break;
                    }
                    --nesting;
                    continue;
                }
                if (nesting != 0 || f.kind != tk::ident || f.text != "fn") {
                    continue;
                }
                if (at + 2 >= toks_.size() ||
                    toks_[at + 1].kind != tk::ident ||
                    toks_[at + 2].kind != tk::punct ||
                    toks_[at + 2].text != "(") {
                    fail_scan = true;
                    break;
                }
                iface_method_out method;
                method.name = toks_[at + 1].text;
                std::size_t p = at + 3;
                bool closed = false;
                while (p < toks_.size()) {
                    if (toks_[p].kind == tk::punct && toks_[p].text == ")") {
                        closed = true;
                        break;
                    }
                    // a parameter is name or name : type, separated by commas
                    if (toks_[p].kind == tk::ident) {
                        ++method.arity;
                        std::string descriptor;
                        if (p + 2 < toks_.size() &&
                            toks_[p + 1].kind == tk::punct &&
                            toks_[p + 1].text == ":" &&
                            toks_[p + 2].kind == tk::ident) {
                            bool optional = false;
                            std::size_t after = p + 3;
                            if (after < toks_.size() &&
                                toks_[after].kind == tk::punct &&
                                toks_[after].text == "?") {
                                optional = true;
                                ++after;
                            }
                            if (type_descriptor_for(toks_[p + 2].text,
                                                    optional, descriptor)) {
                                method.param_types.push_back(descriptor);
                            } else {
                                method.param_types.push_back(std::string());
                            }
                            p = after;
                        } else {
                            method.param_types.push_back(std::string());
                            ++p;
                        }
                        if (p < toks_.size() && toks_[p].kind == tk::punct &&
                            toks_[p].text == ",") {
                            ++p;
                        }
                    } else {
                        fail_scan = true;
                        break;
                    }
                }
                if (!closed) {
                    fail_scan = true;
                    break;
                }
                ++p; // ')'
                if (p < toks_.size() && toks_[p].kind == tk::punct &&
                    toks_[p].text == ":") {
                    ++p;
                    bool optional = false;
                    if (p < toks_.size() && toks_[p].kind == tk::ident) {
                        std::size_t after = p + 1;
                        if (after < toks_.size() &&
                            toks_[after].kind == tk::punct &&
                            toks_[after].text == "?") {
                            optional = true;
                            ++after;
                        }
                        if (!type_descriptor_for(toks_[p].text, optional,
                                                 method.return_type)) {
                            method.return_type.clear();
                        }
                        p = after;
                    }
                }
                info.methods.push_back(std::move(method));
                at = p;
                // skip to the next ';' so stray tokens cannot be mistaken for
                // another method declaration
                while (at < toks_.size() &&
                       !(toks_[at].kind == tk::punct &&
                         toks_[at].text == ";") &&
                       !(toks_[at].kind == tk::punct &&
                         toks_[at].text == "}")) {
                    ++at;
                }
                if (at < toks_.size() && toks_[at].kind == tk::punct &&
                    toks_[at].text == "}") {
                    break;
                }
            }
            if (fail_scan) {
                continue;
            }
            if (interfaces_.count(name) != 0) {
                // a duplicate local declaration or a clash with an import is
                // reported when the declaration itself is parsed
                if (!interface_declared_[name]) {
                    visible_interfaces_[name] = true;
                }
                continue;
            }
            interfaces_[name] = std::move(info);
            interface_declared_[name] = true;
        }
    }

    void skip_import() {
        take();
        if (peek().kind != tk::string) {
            fail("expected an import path", peek());
        }
        take();
        expect(";");
    }

    std::string function_target(const std::string& name, const token& where) {
        auto local = local_functions_.find(name);
        if (local != local_functions_.end()) {
            return local->second;
        }
        auto imported = visible_functions_.find(name);
        if (imported != visible_functions_.end()) {
            return imported->second;
        }
        fail("unknown function: " + name, where);
    }

    const token& peek(std::size_t ahead = 0) const {
        std::size_t at = pos_ + ahead;
        if (at >= toks_.size()) {
            return toks_.back();
        }
        return toks_[at];
    }

    const token& take() {
        const token& t = peek();
        current_line_ = t.line;
        if (pos_ + 1 < toks_.size()) {
            ++pos_;
        }
        return t;
    }

    bool is_ident(const char* s) const {
        return peek().kind == tk::ident && peek().text == s;
    }

    bool accept(const char* text) {
        if (peek().kind == tk::end || peek().text != text) {
            return false;
        }
        // punctuation must not be matched by a string literal that happens to
        // contain the same characters, and keywords must be real names
        bool want_punct = !(std::isalpha(static_cast<unsigned char>(text[0])) ||
                            text[0] == '_');
        if (want_punct && peek().kind != tk::punct) {
            return false;
        }
        if (!want_punct && peek().kind != tk::ident) {
            return false;
        }
        take();
        return true;
    }

    const token& expect(const char* text) {
        if (!accept(text)) {
            fail(std::string("expected '") + text + "'", peek());
        }
        return toks_[pos_ == 0 ? 0 : pos_ - 1];
    }

    [[noreturn]] static void fail(const std::string& msg, const token& t) {
        throw lang_error(msg, t.line, t.column);
    }

    bool at_statement_end() const {
        return peek().kind == tk::end || peek().text == ";" || peek().text == "}";
    }

    void scan_globals() {
        int depth = 0;
        for (std::size_t i = 0; i + 1 < toks_.size(); ++i) {
            const token& t = toks_[i];
            if (t.kind == tk::punct && t.text == "{") {
                ++depth;
            } else if (t.kind == tk::punct && t.text == "}") {
                if (depth > 0) {
                    --depth;
                }
            } else if (depth == 0 && t.kind == tk::ident &&
                       t.text == "var" && toks_[i + 1].kind == tk::ident) {
                const std::string& name = toks_[i + 1].text;
                if (globals_.count(name) == 0) {
                    globals_[name] = static_cast<std::uint16_t>(
                        global_base_ + global_count_);
                    ++global_count_;
                    has_globals_ = true;
                }
            }
        }
    }

    void parse_global() {
        expect("var");
        const token& name = peek();
        if (name.kind != tk::ident) {
            fail("expected global name", name);
        }
        take();
        auto it = globals_.find(name.text);
        if (it == globals_.end()) {
            fail("global was not declared at top level", name);
        }
        std::string declared_type;
        if (accept(":")) {
            declared_type = annotation();
        }
        expect("=");
        // a global initialiser borrows the function body stream, so the whole
        // parser state is put aside and restored by hand
        auto saved_body = body_;
        auto saved_locals = locals_;
        auto saved_slots = slot_count_;
        auto saved_arity = arity_;
        auto saved_prefix = prefix_;
        auto saved_loops = loops_;
        bool saved_box_locals = box_locals_;
        auto saved_boxed_slots = boxed_slots_;
        auto saved_predeclared = predeclared_slots_;
        body_ = init_body_.get();
        locals_.clear();
        slot_count_ = 0;
        arity_ = 0;
        prefix_ = init_name();
        loops_.clear();
        box_locals_ = false;
        boxed_slots_.clear();
        predeclared_slots_.clear();
        expr();
        if (!declared_type.empty()) {
            emit("check_type " + escape_string(declared_type));
            global_types_[it->second] = declared_type;
        }
        emit("store_global " + std::to_string(it->second));
        expect(";");
        body_ = saved_body;
        locals_ = saved_locals;
        slot_count_ = saved_slots;
        arity_ = saved_arity;
        prefix_ = saved_prefix;
        loops_ = saved_loops;
        box_locals_ = saved_box_locals;
        boxed_slots_ = std::move(saved_boxed_slots);
        predeclared_slots_ = std::move(saved_predeclared);
    }

    void parse_extern_function() {
        expect("extern");
        expect("fn");
        const token& name = peek();
        if (name.kind != tk::ident) {
            fail("expected extern function name", name);
        }
        if (name.text == "__vx_entry" || name.text == "__vx_init") {
            fail("reserved function name", name);
        }
        std::string fname = name.text;
        take();
        for (const auto& f : funcs_) {
            if (f.name == mangle(fname)) {
                fail("duplicate function: " + fname, name);
            }
        }
        expect("(");
        std::uint16_t arity = 0;
        if (!accept(")")) {
            while (true) {
                const token& p = peek();
                if (p.kind != tk::ident) {
                    fail("expected parameter name", p);
                }
                take();
                if (accept(":")) {
                    annotation();
                }
                ++arity;
                if (accept(")")) {
                    break;
                }
                expect(",");
            }
        }
        if (accept(":")) {
            annotation(); // return type, consumed for syntax
        }
        expect(";");
        extern_functions_[fname] = arity;
        // make sure the assembler can resolve call_native for this extern
        native_ensure_registered(fname, arity, arity, arity);

        // emit a wrapper function so extern fns work as values, module exports,
        // and import targets. direct calls inside this module still emit call_native.
        std::string mangled = mangle(fname);
        std::ostringstream body;
        for (std::uint16_t i = 0; i < arity; ++i) {
            body << "    load_local " << i << "\n";
        }
        body << "    call_native " << escape_string(fname) << " " << arity << "\n";
        body << "    ret\n";
        fn_out f;
        f.name = mangled;
        f.arity = arity;
        f.min_arity = arity;
        f.locals = 0;
        f.body = body.str();
        funcs_.push_back(std::move(f));
        local_functions_[fname] = mangled;
    }

    void parse_function() {
        expect("fn");
        const token& name = peek();
        if (name.kind != tk::ident) {
            fail("expected function name", name);
        }
        std::string function_name;
        std::string method_type;
        std::string method_name;
        bool is_method = false;
        if (peek(1).kind == tk::punct && peek(1).text == ".") {
            // fn Type.method(self, ...)
            method_type = name.text;
            if (local_types_.count(method_type) == 0) {
                fail("method for unknown type: " + method_type, name);
            }
            take();
            expect(".");
            const token& m = peek();
            if (m.kind != tk::ident) {
                fail("expected method name", m);
            }
            method_name = m.text;
            take();
            function_name = method_type + "__" + method_name;
            is_method = true;
        } else {
            if (name.text == "__vx_entry" || name.text == "__vx_init") {
                fail("reserved function name", name);
            }
            function_name = name.text;
            take();
        }
        const std::string mangled = mangle(function_name);
        // duplicates are caught by walking everything compiled so far, which is
        // tolerable only because functions cannot nest at this level
        for (const auto& f : funcs_) {
            if (f.name == mangled) {
                fail("duplicate function: " + function_name, name);
            }
        }

        auto saved_body = body_;
        auto saved_locals = locals_;
        auto saved_slots = slot_count_;
        auto saved_arity = arity_;
        auto saved_prefix = prefix_;
        auto saved_loops = loops_;
        auto saved_defers = std::move(defers_);
        defers_.clear();
        auto saved_try_depth = try_depth_;
        bool saved_box_locals = box_locals_;
        auto saved_boxed_slots = boxed_slots_;
        auto saved_predeclared = predeclared_slots_;
        auto saved_slot_types = slot_types_;

        auto body = std::make_unique<std::ostringstream>();
        body_ = body.get();
        locals_.clear();
        scopes_.clear();
        slot_types_.clear();
        push_scope();
        slot_count_ = 0;
        arity_ = 0;
        prefix_ = label_prefix() + sanitize(function_name);
        loops_.clear();
        try_depth_ = 0;

        expect("(");
        std::vector<std::string> param_types;
        std::uint16_t min_arity = 0;
        bool saw_default = false;
        if (!accept(")")) {
            while (true) {
                const token& p = peek();
                if (p.kind != tk::ident) {
                    fail("expected parameter name", p);
                }
                std::uint16_t slot = slot_count_++;
                declare_local(p.text, slot, p);
                ++arity_;
                take();
                std::string annotation_text;
                if (accept(":")) {
                    annotation_text = annotation();
                }
                const bool has_default = accept("=");
                if (saw_default && !has_default) {
                    fail("parameters after a default need a default", p);
                }
                if (has_default) {
                    if (!saw_default) {
                        min_arity = static_cast<std::uint16_t>(arity_ - 1);
                        saw_default = true;
                    }
                    // a missing argument arrives as null, so an explicit null
                    // also asks for the default. the expression runs at entry,
                    // before annotations and before parameters are boxed.
                    std::string skip = label("default");
                    emit("load_local " + std::to_string(slot));
                    emit("push_null");
                    emit("eq");
                    emit("jz " + skip);
                    expr();
                    emit("store_local " + std::to_string(slot));
                    emit_label(skip);
                }
                param_types.push_back(std::move(annotation_text));
                if (accept(")")) {
                    break;
                }
                if (comma_then_close(")")) {
                    break;
                }
            }
        }
        std::string return_type;
        if (accept(":")) {
            return_type = annotation();
        }

        expect("{");
        std::string saved_return_type = current_return_type_;
        current_return_type_ = return_type;
        for (std::size_t i = 0; i < param_types.size(); ++i) {
            if (param_types[i].empty()) {
                continue;
            }
            emit("load_local " + std::to_string(i));
            emit("check_type " + escape_string(param_types[i]));
        }
        box_locals_ = body_contains_lambda();
        boxed_slots_.clear();
        predeclared_slots_.clear();
        if (box_locals_) {
            for (std::uint16_t i = 0; i < arity_; ++i) {
                box_parameter(i);
            }
        }
        predeclare_local_functions();
        while (!accept("}")) {
            if (peek().kind == tk::end) {
                fail("unterminated function body", peek());
            }
            statement();
        }
        emit("push_null");
        if (!current_return_type_.empty()) {
            emit("check_type " + escape_string(current_return_type_));
        }
        emit("ret");

        std::uint16_t defer_exception_slot =
            defers_.empty() ? 0 : temp_slot();
        std::string function_body =
            defers_.empty() ? body->str()
                            : finish_defer_body(body->str(), prefix_,
                                                defer_exception_slot);

        fn_out f;
        f.name = mangled;
        f.arity = arity_;
        f.min_arity = saw_default ? min_arity : arity_;
        f.locals = static_cast<std::uint16_t>(slot_count_ - arity_);
        f.body = std::move(function_body);
        f.param_types = std::move(param_types);
        f.return_type = return_type;
        funcs_.push_back(std::move(f));

        if (is_method) {
            auto& type = local_types_[method_type];
            for (const auto& existing : type.methods) {
                if (existing.first == method_name) {
                    fail("duplicate method: " + method_name, name);
                }
            }
            type.methods.push_back({method_name, mangled});
        }

        locals_ = saved_locals;
        slot_count_ = saved_slots;
        arity_ = saved_arity;
        prefix_ = saved_prefix;
        loops_ = saved_loops;
        defers_ = std::move(saved_defers);
        try_depth_ = saved_try_depth;
        box_locals_ = saved_box_locals;
        boxed_slots_ = std::move(saved_boxed_slots);
        predeclared_slots_ = std::move(saved_predeclared);
        current_return_type_ = saved_return_type;
        slot_types_ = std::move(saved_slot_types);
        body_ = saved_body;
        scopes_.clear();
    }

    void parse_type() {
        expect("type");
        const token& name = peek();
        if (name.kind != tk::ident) {
            fail("expected type name", name);
        }
        auto found = local_types_.find(name.text);
        if (found == local_types_.end()) {
            fail("type was not scanned", name);
        }
        if (found->second.declared) {
            fail("duplicate type: " + name.text, name);
        }
        take();
        std::vector<std::string> implements_names;
        if (accept("implements")) {
            while (true) {
                const token& iface = peek();
                if (iface.kind != tk::ident) {
                    fail("expected interface name", iface);
                }
                if (interfaces_.count(iface.text) == 0) {
                    if (!lenient_types_) {
                        fail("unknown interface: " + iface.text, iface);
                    }
                }
                if (std::find(implements_names.begin(), implements_names.end(),
                              iface.text) != implements_names.end()) {
                    fail("duplicate interface: " + iface.text, iface);
                }
                implements_names.push_back(iface.text);
                take();
                if (!accept(",")) {
                    break;
                }
            }
        }
        expect("{");
        std::vector<std::string> fields;
        std::vector<std::string> field_types;
        if (!accept("}")) {
            while (true) {
                const token& f = peek();
                if (f.kind != tk::ident) {
                    fail("expected field name", f);
                }
                for (const auto& seen : fields) {
                    if (seen == f.text) {
                        fail("duplicate field: " + f.text, f);
                    }
                }
                fields.push_back(f.text);
                take();
                if (accept(":")) {
                    field_types.push_back(annotation());
                } else {
                    field_types.push_back(std::string());
                }
                if (accept("}")) {
                    break;
                }
                expect(",");
                if (accept("}")) {
                    break;
                }
            }
        }
        accept(";");
        // the parsed field order must equal the scan exactly, which turns a
        // reordered declaration into an error instead of a shifted record
        if (fields != found->second.fields) {
            fail("field list does not match the scanned type", name);
        }
        if (field_types != found->second.field_types) {
            fail("field types do not match the scanned type", name);
        }
        if (implements_names != found->second.implements) {
            fail("implements list does not match the scanned type", name);
        }
        found->second.line = name.line;
        found->second.column = name.column;
        found->second.declared = true;
    }

    // consume one interface declaration. the scanned definition already holds
    // the method table, so this pass validates names and marks it declared.
    void parse_interface() {
        expect("interface");
        const token& name = peek();
        if (name.kind != tk::ident) {
            fail("expected interface name", name);
        }
        auto found = interfaces_.find(name.text);
        if (found == interfaces_.end()) {
            fail("interface was not scanned", name);
        }
        if (interface_declared_[name.text] && found->second.declared) {
            fail("duplicate interface: " + name.text, name);
        }
        take();
        if (visible_interfaces_.count(name.text) != 0) {
            fail("interface conflicts with an import: " + name.text, name);
        }
        expect("{");
        std::size_t method_at = 0;
        while (!accept("}")) {
            const token& f = peek();
            if (f.kind == tk::end) {
                fail("unterminated interface body", f);
            }
            if (!is_ident("fn")) {
                fail("expected fn in interface", f);
            }
            take();
            const token& mname = peek();
            if (mname.kind != tk::ident) {
                fail("expected interface method name", mname);
            }
            if (method_at >= found->second.methods.size() ||
                found->second.methods[method_at].name != mname.text) {
                fail("interface method does not match its scan", mname);
            }
            take();
            expect("(");
            std::uint16_t arity = 0;
            if (!accept(")")) {
                while (true) {
                    const token& p = peek();
                    if (p.kind != tk::ident) {
                        fail("expected parameter name", p);
                    }
                    take();
                    if (accept(":")) {
                        annotation();
                    }
                    ++arity;
                    if (accept(")")) {
                        break;
                    }
                    expect(",");
                }
            }
            if (arity != found->second.methods[method_at].arity) {
                fail("interface method arity does not match its scan", mname);
            }
            if (accept(":")) {
                annotation();
            }
            if (!accept(";")) {
                fail("expected ';' after interface method", peek());
            }
            ++method_at;
        }
        if (method_at != found->second.methods.size()) {
            fail("interface method count does not match its scan", name);
        }
        found->second.declared = true;
    }

    static bool descriptor_assignable(const types::descriptor& from,
                                      const types::descriptor& to) {
        // gradual typing: an unannotated or explicitly any side never blocks a
        // conformance check. the runtime still enforces concrete annotations.
        if (from.kind == types::category::any ||
            to.kind == types::category::any) {
            return true;
        }
        if (from.kind == types::category::null_value) {
            return to.kind == types::category::null_value || to.optional;
        }
        if (from.optional && !to.optional) {
            return false;
        }
        switch (to.kind) {
        case types::category::any:
            return true;
        case types::category::null_value:
            return from.kind == types::category::null_value;
        case types::category::integer:
            return from.kind == types::category::integer;
        case types::category::real:
            return from.kind == types::category::integer ||
                   from.kind == types::category::real;
        case types::category::number:
            return from.kind == types::category::integer ||
                   from.kind == types::category::real ||
                   from.kind == types::category::number;
        case types::category::string:
            return from.kind == types::category::string;
        case types::category::list:
            return from.kind == types::category::list;
        case types::category::map:
            return from.kind == types::category::map;
        case types::category::function:
            return from.kind == types::category::function;
        case types::category::record:
            return from.kind == types::category::record &&
                   from.name == to.name;
        case types::category::interface: {
            if (from.kind != types::category::interface) {
                return false;
            }
            for (const auto& required : to.methods) {
                bool found = false;
                for (const auto& have : from.methods) {
                    if (have.name == required.name &&
                        have.arity == required.arity) {
                        found = true;
                        break;
                    }
                }
                if (!found) {
                    return false;
                }
            }
            return true;
        }
        }
        return false;
    }

    static bool type_assignable(const std::string& from_text,
                                const std::string& to_text) {
        if (to_text.empty()) {
            return true;
        }
        types::descriptor from;
        types::descriptor to;
        std::string error;
        if (from_text.empty()) {
            from = types::descriptor{};
        } else if (!types::parse(from_text, from, error)) {
            return false;
        }
        if (!types::parse(to_text, to, error)) {
            return false;
        }
        return descriptor_assignable(from, to);
    }

    const fn_out* function_by_name(const std::string& name) const {
        for (const auto& f : funcs_) {
            if (f.name == name) {
                return &f;
            }
        }
        return nullptr;
    }

    // called once every body is compiled: every record that named an
    // interface must carry a method with a compatible signature. variance is
    // the usual one, parameters accept what the promise promised and returns
    // deliver no more than the promise allows.
    void validate_interfaces() {
        for (const auto& entry : local_types_) {
            const type_out& type = entry.second;
            for (const std::string& iface_name : type.implements) {
                auto iface = interfaces_.find(iface_name);
                if (iface == interfaces_.end()) {
                    if (lenient_types_) {
                        continue;
                    }
                    throw lang_error("unknown interface: " + iface_name,
                                     type.line, type.column);
                }
                for (const auto& required : iface->second.methods) {
                    auto method = std::find_if(
                        type.methods.begin(), type.methods.end(),
                        [&](const std::pair<std::string, std::string>& m) {
                            return m.first == required.name;
                        });
                    if (method == type.methods.end()) {
                        throw lang_error(
                            types::short_name(type.name) + " does not implement " +
                                required.name + " from " + iface_name,
                            type.line, type.column);
                    }
                    const fn_out* fn = function_by_name(method->second);
                    if (fn == nullptr) {
                        throw lang_error("missing method body for " +
                                             required.name,
                                         type.line, type.column);
                    }
                    if (fn->arity != required.arity) {
                        throw lang_error(
                            types::short_name(type.name) + "." + required.name +
                                " has the wrong arity for " + iface_name,
                            type.line, type.column);
                    }
                    for (std::size_t i = 1; i < required.arity; ++i) {
                        const std::string have =
                            i < fn->param_types.size() ? fn->param_types[i]
                                                       : std::string();
                        const std::string want =
                            i < required.param_types.size()
                                ? required.param_types[i]
                                : std::string();
                        if (!type_assignable(want, have)) {
                            throw lang_error(
                                types::short_name(type.name) + "." +
                                    required.name + " parameter " +
                                    std::to_string(i) +
                                    " is not compatible with " + iface_name,
                                type.line, type.column);
                        }
                    }
                    if (!type_assignable(fn->return_type, required.return_type)) {
                        throw lang_error(
                            types::short_name(type.name) + "." + required.name +
                                " return type is not compatible with " +
                                iface_name,
                            type.line, type.column);
                    }
                }
            }
        }
    }


    static std::string sanitize(const std::string& s) {
        std::string out;
        for (char c : s) {
            if (std::isalnum(static_cast<unsigned char>(c)) || c == '_') {
                out.push_back(c);
            } else {
                out.push_back('_');
            }
        }
        return out;
    }

    std::string label(const char* kind) {
        return prefix_ + "__" + kind + std::to_string(++label_id_);
    }

    // a break or continue that leaves a try body must run its try_end first,
    // otherwise the handler would stay on the stack after the jump. this only
    // emits cleanup for the jump and leaves the lexical depth untouched.
    void emit_try_exits(std::size_t down_to) {
        for (std::size_t d = try_depth_; d > down_to; --d) {
            emit("try_end");
        }
    }

    // the compiler does not build bytecode. it prints assembly into a string,
    // then the assembler tokenizes that string right back into instructions. a
    // parser feeding a printer feeding a parser, because apparently one parse
    // was not enough ceremony for a language this size.
    void emit(const std::string& text) {
        if (body_ == nullptr) {
            throw lang_error("internal: no output stream", 1, 1);
        }
        // .line directives let the assembler build a bytecode to source line
        // table for the debugger without changing the instruction stream
        if (current_line_ != 0) {
            *body_ << ".line " << current_line_ << "\n";
        }
        *body_ << "    " << text << "\n";
    }

    void emit_label(const std::string& name) {
        *body_ << name << ":\n";
    }

    // one deferred call, guarded by its flag. both cleanup blocks use this so
    // the normal return and the exception path stay in the same order.
    void emit_defer_invocation(std::string& out, const defer_call& d,
                               const std::string& skip) const {
        out += "    load_local " + std::to_string(d.flag) + "\n";
        out += "    jz " + skip + "\n";
        out += "    load_local " + std::to_string(d.target) + "\n";
        for (std::uint16_t arg : d.args) {
            out += "    load_local " + std::to_string(arg) + "\n";
        }
        if (d.member.empty()) {
            out += "    call_value " + std::to_string(d.args.size()) + "\n";
        } else {
            out += "    call_member " + escape_string(d.member) + " " +
                   std::to_string(d.args.size()) + "\n";
        }
        out += "    pop\n";
        out += skip + ":\n";
    }

    // patch returns to a shared cleanup block and add an exception handler that
    // runs the same defers before rethrowing. labels do not emit bytes, so the
    // prologue only costs the handler and the flag initializations.
    std::string finish_defer_body(const std::string& original,
                                  const std::string& prefix,
                                  std::uint16_t exception_slot) const {
        const std::string cleanup = prefix + "_defer_cleanup";
        const std::string handler = prefix + "_defer_handler";
        const std::string done = prefix + "_defer_done";

        std::string out = prefix + "_defer_enter:\n";
        for (const defer_call& d : defers_) {
            out += "    push 0\n";
            out += "    store_local " + std::to_string(d.flag) + "\n";
        }
        out += "    try_begin " + handler + "\n";

        std::istringstream input(original);
        std::string line;
        while (std::getline(input, line)) {
            if (line == "    ret") {
                out += "    jmp " + cleanup + "\n";
            } else {
                out += line + "\n";
            }
        }

        out += cleanup + ":\n";
        out += "    try_end\n";
        for (std::size_t i = defers_.size(); i > 0; --i) {
            emit_defer_invocation(out, defers_[i - 1],
                                  prefix + "_defer_skip_c" +
                                      std::to_string(i - 1));
        }
        out += done + ":\n";
        out += "    ret\n";

        out += handler + ":\n";
        out += "    store_local " + std::to_string(exception_slot) + "\n";
        for (std::size_t i = defers_.size(); i > 0; --i) {
            emit_defer_invocation(out, defers_[i - 1],
                                  prefix + "_defer_skip_h" +
                                      std::to_string(i - 1));
        }
        out += "    load_local " + std::to_string(exception_slot) + "\n";
        out += "    throw\n";
        return out;
    }

    // compile the thing being deferred as a value. named functions, builtins,
    // natives and function valued locals all become a value that call_value can
    // invoke later. a plain `obj.method` stays a receiver plus a method name.
    void defer_callee(defer_call& d, const token& where) {
        if (peek().kind != tk::ident) {
            fail("defer expects a call", peek());
        }
        const token name_token = peek();
        take();
        const std::string name = name_token.text;
        var_ref ref;
        bool is_variable = try_lookup_var(name, ref);
        bool is_type = local_types_.count(name) != 0 ||
                       visible_types_.count(name) != 0;
        if (!is_variable && !is_type &&
            local_functions_.count(name) == 0 &&
            visible_functions_.count(name) == 0 &&
            peek().kind == tk::punct && peek().text == "." &&
            peek(1).kind == tk::ident) {
            const std::string combined = name + "_" + peek(1).text;
            if (const native_entry* native = native_by_name(combined)) {
                take();
                take();
                emit("make_function " +
                     escape_string(native_target(*native)));
                return;
            }
        }
        if (is_variable) {
            emit_load_var(ref);
        } else if (is_type) {
            fail("type used as a deferred call", name_token);
        } else if (const builtin_value_info* info =
                       builtin_value_info_for(name)) {
            emit("make_function " +
                 escape_string(builtin_target(name, *info)));
        } else if (const native_entry* native = native_by_name(name)) {
            emit("make_function " + escape_string(native_target(*native)));
        } else if (local_functions_.count(name) == 0 &&
                   visible_functions_.count(name) == 0) {
            fail("unknown variable: " + name, name_token);
        } else {
            emit("make_function " +
                 escape_string(function_target(name, name_token)));
        }
        if (accept(".")) {
            if (peek().kind != tk::ident) {
                fail("expected a method name after .", peek());
            }
            d.member = peek().text;
            take();
        }
        (void)where;
    }

    void defer_statement() {
        const token where = peek();
        take();
        if (!loops_.empty()) {
            fail("defer inside a loop is not supported", where);
        }
        defer_call d;
        d.flag = temp_slot();
        defer_callee(d, where);
        d.target = temp_slot();
        emit("store_local " + std::to_string(d.target));
        if (!accept("(")) {
            fail("defer expects a call", peek());
        }
        if (!accept(")")) {
            while (true) {
                expr();
                std::uint16_t arg = temp_slot();
                emit("store_local " + std::to_string(arg));
                d.args.push_back(arg);
                if (accept(")")) {
                    break;
                }
                if (comma_then_close(")")) {
                    break;
                }
            }
        }
        if (d.args.size() > 65535) {
            fail("too many deferred arguments", where);
        }
        emit("push 1");
        emit("store_local " + std::to_string(d.flag));
        defers_.push_back(std::move(d));
        expect(";");
    }

    void statement() {
        depth_guard guard(*this);
        if (accept(";")) {
            return;
        }
        if (peek().kind == tk::punct && peek().text == "{") {
            scoped_statement();
            return;
        }
        if (is_ident("let") || is_ident("var")) {
            take();
            local_decl();
            return;
        }
        if (is_ident("fn") && peek(1).kind == tk::ident) {
            local_function();
            return;
        }
        // a loop label is recognised by looking three tokens ahead for a colon,
        // so no extra keyword had to be reserved for it
        if (peek().kind == tk::ident && peek(1).kind == tk::punct &&
            peek(1).text == ":" && peek(2).kind == tk::ident &&
            (peek(2).text == "while" || peek(2).text == "do" ||
             peek(2).text == "for")) {
            std::string name = peek().text;
            take();
            take();
            if (is_ident("while")) {
                while_statement(name);
            } else if (is_ident("do")) {
                do_while_statement(name);
            } else {
                for_statement(name);
            }
            return;
        }
        if (looks_like_destructuring_assignment()) {
            destructuring_assignment();
            return;
        }
        if (is_ident("if")) {
            if_statement();
            return;
        }
        if (is_ident("while")) {
            while_statement();
            return;
        }
        if (is_ident("do")) {
            do_while_statement();
            return;
        }
        if (is_ident("for")) {
            for_statement();
            return;
        }
        if (is_ident("match")) {
            match_statement();
            return;
        }
        if (is_ident("try")) {
            try_statement();
            return;
        }
        if (is_ident("defer")) {
            defer_statement();
            return;
        }
        if (is_ident("throw")) {
            take();
            expr();
            expect(";");
            emit("throw");
            return;
        }
        if (is_ident("return")) {
            take();
            if (accept(";")) {
                emit("push_null");
            } else {
                expr();
                expect(";");
            }
            if (!current_return_type_.empty()) {
                emit("check_type " + escape_string(current_return_type_));
            }
            emit_try_exits(0);
            emit("ret");
            return;
        }
        if (is_ident("break") || is_ident("continue")) {
            const bool is_break = is_ident("break");
            const token where = peek();
            take();
            std::string name;
            if (peek().kind == tk::ident) {
                name = peek().text;
                take();
            }
            expect(";");
            const loop_scope& target =
                find_loop(name, is_break ? "break" : "continue", where);
            emit_try_exits(target.try_depth);
            emit("jmp " + (is_break ? target.break_label
                                    : target.continue_label));
            return;
        }
        if (is_ident("assert") && peek(1).text != "(") {
            take();
            expr();
            expect(";");
            emit("assert");
            emit("pop");
            return;
        }
        if (is_ident("print") && peek(1).text != "(") {
            take();
            expr();
            expect(";");
            emit("print");
            return;
        }

        // assignment to a field or index chain: p.x = v, xs[i] = v,
        // xs[i].x = v, and the compound forms
        if (looks_like_place_assignment()) {
            place_assignment(true);
            return;
        }

        // simple assignment (locals and globals), plain or compound
        if (simple_assignment(true)) {
            return;
        }

        expr();
        expect(";");
        emit("pop");
    }

    // a variable declared with an annotation keeps that promise across
    // reassignment. the value is already on top of the stack, so the check
    // leaves it in place for the store that follows.
    void emit_store_check(const var_ref& ref) {
        std::string type;
        if (ref.at == var_ref::where::local) {
            auto it = slot_types_.find(ref.index);
            if (it != slot_types_.end()) {
                type = it->second;
            }
        } else if (ref.at == var_ref::where::global) {
            auto it = global_types_.find(ref.index);
            if (it != global_types_.end()) {
                type = it->second;
            }
        }
        if (!type.empty()) {
            emit("check_type " + escape_string(type));
        }
    }

    bool simple_assignment(bool semicolon) {
        if (peek().kind != tk::ident || peek(1).kind != tk::punct) {
            return false;
        }
        std::string target = peek().text;
        std::string op = peek(1).text;
        const char* compound = compound_mnemonic(op);
        bool coalesce = op == "?" "?=";
        bool logical = logical_assignment(op);
        if (op != "=" && compound == nullptr && !coalesce && !logical) {
            return false;
        }
        take();
        take();
        // the target is resolved before the right side is compiled, so
        // x = x + 1 reads the same binding it later writes
        var_ref ref = lookup_var(target, peek());
        if (coalesce) {
            emit_load_var(ref);
            coalesce_tail();
        } else if (logical) {
            emit_load_var(ref);
            logical_assign_tail(op);
        } else if (compound != nullptr) {
            emit_load_var(ref);
            expr();
            emit(compound);
        } else {
            expr();
        }
        if (semicolon) {
            expect(";");
        }
        emit_store_check(ref);
        emit_store_var(ref);
        return true;
    }

    // an assignment target is a variable followed by any mix of field reads
    // and index reads, such as xs[i].point.name. the whole chain is scanned
    // before anything is emitted so a plain expression statement that merely
    // starts the same way is never mistaken for an assignment.
    bool looks_like_place_assignment() const {
        if (peek().kind != tk::ident) {
            return false;
        }
        std::size_t at = pos_ + 1;
        bool saw_place = false;
        while (at < toks_.size()) {
            if (toks_[at].kind == tk::punct && toks_[at].text == "." &&
                at + 1 < toks_.size() && toks_[at + 1].kind == tk::ident) {
                saw_place = true;
                at += 2;
                continue;
            }
            if (toks_[at].kind == tk::punct && toks_[at].text == "[") {
                int depth = 0;
                std::size_t close = at;
                for (; close < toks_.size(); ++close) {
                    if (toks_[close].kind != tk::punct) {
                        continue;
                    }
                    if (toks_[close].text == "[") {
                        ++depth;
                    } else if (toks_[close].text == "]") {
                        if (--depth == 0) {
                            break;
                        }
                    }
                }
                if (close >= toks_.size()) {
                    return false;
                }
                saw_place = true;
                at = close + 1;
                continue;
            }
            break;
        }
        if (!saw_place || at >= toks_.size() || toks_[at].kind != tk::punct) {
            return false;
        }
        const std::string& op = toks_[at].text;
        return op == "=" || op == "?" "?=" || logical_assignment(op) ||
               compound_mnemonic(op) != nullptr;
    }

    // every container and index in the chain is evaluated exactly once and
    // parked in an anonymous local. the value is then written through the
    // innermost place, which the vm performs as a real store on the record or
    // list that the earlier links selected.
    void place_assignment(bool semicolon) {
        const token& base = peek();
        var_ref base_ref = lookup_var(base.text, base);
        take();
        std::uint16_t current = temp_slot();
        emit_load_var(base_ref);
        emit("store_local " + std::to_string(current));

        std::vector<place_step> steps;
        while (true) {
            if (peek().kind == tk::punct && peek().text == ".") {
                take();
                const token& member = peek();
                if (member.kind != tk::ident) {
                    fail("expected field name", member);
                }
                steps.push_back(place_step{true, member.text, 0});
                take();
                continue;
            }
            if (peek().kind == tk::punct && peek().text == "[") {
                take();
                expr();
                expect("]");
                std::uint16_t index = temp_slot();
                emit("store_local " + std::to_string(index));
                steps.push_back(place_step{false, "", index});
                continue;
            }
            break;
        }

        const std::string op = peek().text;
        const char* compound = compound_mnemonic(op);
        bool coalesce = op == "?" "?=";
        bool logical = logical_assignment(op);
        if (op != "=" && compound == nullptr && !coalesce && !logical) {
            fail("expected assignment after place", peek());
        }
        take();

        // walk every link but the last, each time replacing current with the
        // container that the next link selects
        for (std::size_t i = 0; i + 1 < steps.size(); ++i) {
            const place_step& s = steps[i];
            emit("load_local " + std::to_string(current));
            if (s.field) {
                emit("load_field " + escape_string(s.name));
            } else {
                emit("load_local " + std::to_string(s.index));
                emit("load_index");
            }
            std::uint16_t next = temp_slot();
            emit("store_local " + std::to_string(next));
            current = next;
        }

        const place_step& last = steps.back();
        if (compound != nullptr || coalesce || logical) {
            emit("load_local " + std::to_string(current));
            if (last.field) {
                emit("load_field " + escape_string(last.name));
            } else {
                emit("load_local " + std::to_string(last.index));
                emit("load_index");
            }
            if (coalesce) {
                coalesce_tail();
            } else if (logical) {
                logical_assign_tail(op);
            } else {
                expr();
                emit(compound);
            }
        } else {
            expr();
        }
        if (semicolon) {
            expect(";");
        }
        std::uint16_t item = temp_slot();
        emit("store_local " + std::to_string(item));
        emit("load_local " + std::to_string(current));
        if (last.field) {
            emit("load_local " + std::to_string(item));
            emit("store_field " + escape_string(last.name));
        } else {
            emit("load_local " + std::to_string(last.index));
            emit("load_local " + std::to_string(item));
            emit("store_index");
        }
    }

    // find a ++ or -- that directly follows an assignable place. calls are not
    // places, so a '(' at the end stops the scan and leaves the operator for the
    // normal expression parser to reject.
    const token* mutation_operator() const {
        if (peek().kind != tk::ident) {
            return nullptr;
        }
        std::size_t at = pos_ + 1;
        while (at < toks_.size()) {
            if (toks_[at].kind == tk::punct && toks_[at].text == "." &&
                at + 1 < toks_.size() && toks_[at + 1].kind == tk::ident) {
                at += 2;
                continue;
            }
            if (toks_[at].kind == tk::punct && toks_[at].text == "[") {
                int depth = 0;
                std::size_t close = at;
                for (; close < toks_.size(); ++close) {
                    if (toks_[close].kind != tk::punct) {
                        continue;
                    }
                    if (toks_[close].text == "[") {
                        ++depth;
                    } else if (toks_[close].text == "]") {
                        if (--depth == 0) {
                            break;
                        }
                    }
                }
                if (close >= toks_.size()) {
                    return nullptr;
                }
                at = close + 1;
                continue;
            }
            break;
        }
        if (at < toks_.size() && toks_[at].kind == tk::punct &&
            (toks_[at].text == "++" || toks_[at].text == "--")) {
            return &toks_[at];
        }
        return nullptr;
    }

    // ++ and -- are sugar for read, add/sub one, and write. the prefix form
    // yields the new value and the postfix form yields the old one. every
    // container and index in a place chain is evaluated exactly once.
    void mutation_expression(const token& op, bool prefix) {
        const char* mnemonic = op.text == "++" ? "add" : "sub";
        const token& base = peek();
        if (base.kind != tk::ident) {
            fail("increment expects a variable or place", base);
        }
        var_ref base_ref = lookup_var(base.text, base);
        take();

        std::vector<place_step> steps;
        while (true) {
            if (accept(".")) {
                const token& member = peek();
                if (member.kind != tk::ident) {
                    fail("expected field name", member);
                }
                steps.push_back(place_step{true, member.text, 0});
                take();
                continue;
            }
            if (accept("[")) {
                expr();
                expect("]");
                std::uint16_t index = temp_slot();
                emit("store_local " + std::to_string(index));
                steps.push_back(place_step{false, "", index});
                continue;
            }
            break;
        }
        if (!prefix && !accept(op.text.c_str())) {
            fail("expected '" + op.text + "'", peek());
        }

        std::uint16_t old = temp_slot();
        std::uint16_t fresh = temp_slot();

        if (steps.empty()) {
            emit_load_var(base_ref);
            emit("store_local " + std::to_string(old));
            emit("load_local " + std::to_string(old));
            emit("push 1");
            emit(mnemonic);
            emit("store_local " + std::to_string(fresh));
            emit("load_local " + std::to_string(fresh));
            emit_store_check(base_ref);
            emit_store_var(base_ref);
        } else {
            std::uint16_t current = temp_slot();
            emit_load_var(base_ref);
            emit("store_local " + std::to_string(current));

            for (std::size_t i = 0; i + 1 < steps.size(); ++i) {
                const place_step& s = steps[i];
                emit("load_local " + std::to_string(current));
                if (s.field) {
                    emit("load_field " + escape_string(s.name));
                } else {
                    emit("load_local " + std::to_string(s.index));
                    emit("load_index");
                }
                std::uint16_t next = temp_slot();
                emit("store_local " + std::to_string(next));
                current = next;
            }

            const place_step& last = steps.back();
            emit("load_local " + std::to_string(current));
            if (last.field) {
                emit("load_field " + escape_string(last.name));
            } else {
                emit("load_local " + std::to_string(last.index));
                emit("load_index");
            }
            emit("store_local " + std::to_string(old));
            emit("load_local " + std::to_string(old));
            emit("push 1");
            emit(mnemonic);
            emit("store_local " + std::to_string(fresh));

            emit("load_local " + std::to_string(current));
            if (last.field) {
                emit("load_local " + std::to_string(fresh));
                emit("store_field " + escape_string(last.name));
            } else {
                emit("load_local " + std::to_string(last.index));
                emit("load_local " + std::to_string(fresh));
                emit("store_index");
            }
        }

        if (prefix) {
            emit("load_local " + std::to_string(fresh));
        } else {
            emit("load_local " + std::to_string(old));
        }
    }

    // temporaries are never recycled, they just raise the frame size, which is
    // cheaper than tracking when a slot stops being live
    std::uint16_t temp_slot() {
        return slot_count_++;
    }

    // a function that contains a function literal or a named local function
    // may hand its locals to a closure, so those locals live in heap cells
    // shared by every closure over the same slot. scanning the body before
    // compiling it keeps plain functions on direct stack slots and out of the
    // cell path.
    bool body_contains_lambda() const {
        // the depth starts at one because the opening brace was already taken,
        // so the matching close would otherwise look like the end of the body
        int depth = 1;
        for (std::size_t i = pos_; i < toks_.size(); ++i) {
            const token& t = toks_[i];
            if (t.kind == tk::punct && t.text == "{") {
                ++depth;
            } else if (t.kind == tk::punct && t.text == "}") {
                if (--depth == 0) {
                    return false;
                }
            } else if (t.kind == tk::ident && t.text == "fn" &&
                       i + 2 < toks_.size()) {
                const token& next = toks_[i + 1];
                if (next.kind == tk::punct && next.text == "(") {
                    return true;
                }
                // fn helper(...) is a named local function
                if (next.kind == tk::ident && toks_[i + 2].kind == tk::punct &&
                    toks_[i + 2].text == "(") {
                    return true;
                }
            }
        }
        return false;
    }

    void box_parameter(std::uint16_t slot) {
        emit("load_local " + std::to_string(slot));
        emit("new_cell");
        emit("store_local " + std::to_string(slot));
        boxed_slots_.insert(slot);
    }

    // the value to store is already on the stack. box it first when the slot
    // was promoted to a cell.
    void store_local_value(std::uint16_t slot) {
        if (box_locals_ && boxed_slots_.count(slot) != 0) {
            emit("new_cell");
        }
        emit("store_local " + std::to_string(slot));
    }

    void declare_user_local(const std::string& name, std::uint16_t slot,
                            const token& where) {
        declare_local(name, slot, where);
        if (box_locals_) {
            boxed_slots_.insert(slot);
        }
    }

    // a nested function may read a local from any enclosing frame. recording
    // the capture on every frame on the way out lets each closure creation
    // receive the same heap cell, so writes stay visible all the way out.
    bool capture_from_outer(const std::string& name, var_ref& out) {
        for (std::size_t fi = outer_.size(); fi-- > 0;) {
            outer_frame& f = outer_[fi];
            bool in_locals = f.locals != nullptr && f.locals->count(name) != 0;
            bool in_captures =
                f.capture_index != nullptr && f.capture_index->count(name) != 0;
            if (!in_locals && !in_captures) {
                continue;
            }
            // every frame between the use and the declaration records the
            // capture, otherwise the middle closure would forward a cell it
            // never received
            for (std::size_t k = outer_.size(); k-- > fi + 1;) {
                outer_frame& mid = outer_[k];
                if (mid.capture_index->count(name) == 0) {
                    std::uint16_t idx = static_cast<std::uint16_t>(
                        mid.captures->size());
                    mid.captures->push_back(name);
                    (*mid.capture_index)[name] = idx;
                }
            }
            if (capture_index_.count(name) == 0) {
                std::uint16_t idx =
                    static_cast<std::uint16_t>(captures_.size());
                captures_.push_back(name);
                capture_index_[name] = idx;
            }
            out.at = var_ref::where::capture;
            out.index = capture_index_[name];
            out.via_cell = true;
            return true;
        }
        return false;
    }

    var_ref lookup_var(const std::string& name, const token& where) {
        auto l = locals_.find(name);
        if (l != locals_.end()) {
            return local_ref(l->second);
        }
        auto c = capture_index_.find(name);
        if (c != capture_index_.end()) {
            return var_ref{var_ref::where::capture, c->second, true};
        }
        var_ref captured;
        if (capture_from_outer(name, captured)) {
            return captured;
        }
        auto g = globals_.find(name);
        if (g != globals_.end()) {
            return var_ref{var_ref::where::global, g->second};
        }
        fail("unknown variable: " + name, where);
    }

    bool try_lookup_var(const std::string& name, var_ref& out) {
        auto l = locals_.find(name);
        if (l != locals_.end()) {
            out = local_ref(l->second);
            return true;
        }
        auto c = capture_index_.find(name);
        if (c != capture_index_.end()) {
            out = var_ref{var_ref::where::capture, c->second, true};
            return true;
        }
        if (capture_from_outer(name, out)) {
            return true;
        }
        auto g = globals_.find(name);
        if (g != globals_.end()) {
            out = var_ref{var_ref::where::global, g->second};
            return true;
        }
        return false;
    }

    var_ref local_ref(std::uint16_t slot) const {
        var_ref r;
        r.at = var_ref::where::local;
        r.index = slot;
        r.via_cell = box_locals_ && boxed_slots_.count(slot) != 0;
        return r;
    }

    void emit_load_var(const var_ref& ref) {
        if (ref.at == var_ref::where::capture) {
            emit("load_local 0");
            emit("load_capture " + std::to_string(ref.index));
        } else {
            const char* kind =
                ref.at == var_ref::where::local ? "load_local" : "load_global";
            emit(std::string(kind) + " " + std::to_string(ref.index));
        }
        if (ref.via_cell) {
            emit("load_cell");
        }
    }

    // load the slot itself rather than the value inside a cell. closure
    // creation uses this so captures alias the cell and not just its value.
    void emit_load_var_address(const var_ref& ref) {
        if (ref.at == var_ref::where::capture) {
            emit("load_local 0");
            emit("load_capture " + std::to_string(ref.index));
            return;
        }
        const char* kind =
            ref.at == var_ref::where::local ? "load_local" : "load_global";
        emit(std::string(kind) + " " + std::to_string(ref.index));
    }

    void emit_store_var(const var_ref& ref) {
        if (ref.at == var_ref::where::capture) {
            emit("load_local 0");
            if (ref.via_cell) {
                emit("load_capture " + std::to_string(ref.index));
                emit("store_cell");
            } else {
                emit("store_capture " + std::to_string(ref.index));
            }
            return;
        }
        if (ref.via_cell) {
            const char* load_kind =
                ref.at == var_ref::where::local ? "load_local" : "load_global";
            emit(std::string(load_kind) + " " + std::to_string(ref.index));
            emit("store_cell");
            return;
        }
        const char* kind =
            ref.at == var_ref::where::local ? "store_local" : "store_global";
        emit(std::string(kind) + " " + std::to_string(ref.index));
    }

    void local_decl() {
        if (peek().kind == tk::punct &&
            (peek().text == "[" || peek().text == "(" ||
             peek().text == "{")) {
            destructuring_decl();
            return;
        }
        const token& name = peek();
        if (name.kind != tk::ident) {
            fail("expected local name", name);
        }
        take();
        std::string declared_type;
        if (accept(":")) {
            declared_type = annotation();
        }
        // let f = fn (...) { ... f(...) ... };  the name has to exist before
        // the literal body is compiled, so bind an empty cell first and store
        // the finished closure into that same cell. only a function that
        // contains a literal has boxed locals, which is exactly the context
        // where this self reference can work.
        bool recursive = box_locals_ && peek().kind == tk::punct &&
                         peek().text == "=" && peek(1).kind == tk::ident &&
                         peek(1).text == "fn" && peek(2).kind == tk::punct &&
                         peek(2).text == "(";
        std::uint16_t slot = slot_count_;
        if (recursive) {
            ++slot_count_;
            declare_user_local(name.text, slot, name);
            if (!declared_type.empty()) {
                slot_types_[slot] = declared_type;
            }

            emit("push_null");
            emit("new_cell");
            emit("store_local " + std::to_string(slot));
            accept("=");
            expr();
            expect(";");
            if (!declared_type.empty()) {
                emit("check_type " + escape_string(declared_type));
            }
            emit("load_local " + std::to_string(slot));
            emit("store_cell");
            return;
        }
        // a declaration without a value still stores something, because a
        // frame slot is not guaranteed to arrive zeroed
        if (accept("=")) {
            expr();
        } else {
            emit("push_null");
        }
        expect(";");
        if (!declared_type.empty()) {
            emit("check_type " + escape_string(declared_type));
        }
        ++slot_count_;
        declare_user_local(name.text, slot, name);
        if (!declared_type.empty()) {
            slot_types_[slot] = declared_type;
        }
        store_local_value(slot);
    }

    // let [a, b] = xs;  binds positions of a list or string. let {x, y} = p;
    // reads record fields by name. the right side is evaluated once into a
    // hidden temp, then each name gets its own slot so capture boxing applies.
    void destructuring_decl() {
        const std::string open = peek().text;
        // braces destructure a record by field name, everything else goes by
        // position, and parentheses are allowed because brackets seemed lonely
        const char* close = open == "[" ? "]" : (open == "{" ? "}" : ")");
        bool fields = open == "{";
        take();
        std::vector<token> names;
        if (!accept(close)) {
            while (true) {
                const token& n = peek();
                if (n.kind != tk::ident) {
                    fail("expected destructured name", n);
                }
                names.push_back(n);
                take();
                if (accept(close)) {
                    break;
                }
                expect(",");
            }
        }
        std::uint16_t source = temp_slot();
        if (accept("=")) {
            expr();
        } else {
            emit("push_null");
        }
        expect(";");
        emit("store_local " + std::to_string(source));
        for (std::size_t i = 0; i < names.size(); ++i) {
            emit("load_local " + std::to_string(source));
            if (fields) {
                emit("load_field " + escape_string(names[i].text));
            } else {
                emit("push " + std::to_string(i));
                emit("load_index");
            }
            std::uint16_t slot = slot_count_++;
            declare_user_local(names[i].text, slot, names[i]);
            store_local_value(slot);
        }
    }

    // fn helper(a) { ... } inside a function binds a closure to a local name.
    // the slot is boxed and bound before the body compiles, so helper can call
    // itself and may capture the surrounding locals by cell. when the block was
    // pre-scanned the cell already exists, so mutual recursion works too.
    void local_function() {
        take();
        const token name = peek();
        if (name.kind != tk::ident) {
            fail("expected function name", name);
        }
        take();
        auto found = locals_.find(name.text);
        bool predeclared = found != locals_.end() &&
                           declared_in_current_scope(name.text) &&
                           predeclared_slots_.count(found->second) != 0;
        // reusing the pre-scanned cell matters; making a second one here would
        // quietly break mutual recursion
        std::uint16_t slot = predeclared ? found->second : slot_count_++;
        if (!predeclared) {
            declare_user_local(name.text, slot, name);
            emit("push_null");
            emit("new_cell");
            emit("store_local " + std::to_string(slot));
        }
        parse_lambda(name.text);
        emit("load_local " + std::to_string(slot));
        emit("store_cell");
    }

    // scan the current braced block for direct child `fn name(...)` declarations
    // and create their cells up front. a function body is skipped by brace depth,
    // so only declarations at this level are hoisted. this lets two local
    // functions call each other and lets a body name one declared later.
    void predeclare_local_functions() {
        if (body_ == nullptr) {
            return;
        }
        std::size_t at = pos_;
        int depth = 0;
        std::vector<std::string> names;
        while (at < toks_.size()) {
            const token& t = toks_[at];
            if (t.kind == tk::end) {
                break;
            }
            if (t.kind == tk::punct) {
                if (t.text == "{") {
                    ++depth;
                    ++at;
                    continue;
                }
                if (t.text == "}") {
                    if (depth == 0) {
                        break;
                    }
                    --depth;
                    ++at;
                    continue;
                }
            }
            if (depth == 0 && t.kind == tk::ident && t.text == "fn" &&
                at + 1 < toks_.size() && toks_[at + 1].kind == tk::ident) {
                // there is no newline token to consult, so a declaration starts
                // after a semicolon or a closing brace and nowhere else
                bool at_statement_start = at == pos_;
                if (!at_statement_start && at > 0) {
                    const token& before = toks_[at - 1];
                    at_statement_start =
                        before.kind == tk::punct &&
                        (before.text == ";" || before.text == "}");
                }
                if (!at_statement_start) {
                    ++at;
                    continue;
                }
                const token& name = toks_[at + 1];
                for (const auto& seen : names) {
                    if (seen == name.text) {
                        fail("duplicate local: " + name.text, name);
                    }
                }
                names.push_back(name.text);
                std::uint16_t slot = slot_count_++;
                declare_user_local(name.text, slot, name);
                emit("push_null");
                emit("new_cell");
                emit("store_local " + std::to_string(slot));
                predeclared_slots_.insert(slot);
                at += 2;
                continue;
            }
            ++at;
        }
    }

    bool declared_in_current_scope(const std::string& name) const {
        if (scopes_.empty()) {
            return false;
        }
        for (const auto& entry : scopes_.back()) {
            if (entry.first == name) {
                return true;
            }
        }
        return false;
    }

    // [a, b] = expr;  and  (a, b) = expr;  assign positions of a list or
    // string to existing names. the right side is evaluated into a temp first,
    // so [a, b] = [b, a]; swaps without a helper.
    bool looks_like_destructuring_assignment() const {
        if (peek().kind != tk::punct ||
            (peek().text != "[" && peek().text != "(")) {
            return false;
        }
        const char* close = peek().text == "[" ? "]" : ")";
        std::size_t at = 1;
        if (!(peek(at).kind == tk::punct && peek(at).text == close)) {
            while (true) {
                if (peek(at).kind != tk::ident) {
                    return false;
                }
                ++at;
                if (peek(at).kind == tk::punct && peek(at).text == close) {
                    break;
                }
                if (!(peek(at).kind == tk::punct && peek(at).text == ",")) {
                    return false;
                }
                ++at;
            }
        }
        ++at;
        return peek(at).kind == tk::punct && peek(at).text == "=";
    }

    void destructuring_assignment() {
        const std::string open = peek().text;
        const char* close = open == "[" ? "]" : ")";
        take();
        std::vector<token> names;
        if (!accept(close)) {
            while (true) {
                const token& n = peek();
                if (n.kind != tk::ident) {
                    fail("expected destructured name", n);
                }
                names.push_back(n);
                take();
                if (accept(close)) {
                    break;
                }
                expect(",");
            }
        }
        expect("=");
        std::uint16_t source = temp_slot();
        expr();
        expect(";");
        emit("store_local " + std::to_string(source));
        for (std::size_t i = 0; i < names.size(); ++i) {
            var_ref ref = lookup_var(names[i].text, names[i]);
            emit("load_local " + std::to_string(source));
            emit("push " + std::to_string(i));
            emit("load_index");
            emit_store_check(ref);
            emit_store_var(ref);
        }
    }

    void push_scope() {
        scopes_.emplace_back();
    }

    void pop_scope() {
        if (scopes_.empty()) {
            return;
        }
        auto& scope = scopes_.back();
        // unwinding backwards restores shadowed bindings in the reverse order
        // they were stacked, which is the only order that works
        for (auto it = scope.rbegin(); it != scope.rend(); ++it) {
            if (it->second < 0) {
                locals_.erase(it->first);
            } else {
                locals_[it->first] = static_cast<std::uint16_t>(it->second);
            }
        }
        scopes_.pop_back();
    }

    // inner blocks may shadow an outer local, the slot stays alive but the
    // outer binding is restored when the scope closes
    void declare_local(const std::string& name, std::uint16_t slot, const token& where) {
        if (!scopes_.empty()) {
            for (const auto& entry : scopes_.back()) {
                if (entry.first == name) {
                    fail("duplicate local: " + name, where);
                }
            }
        }
        int previous = -1;
        auto found = locals_.find(name);
        if (found != locals_.end()) {
            previous = found->second;
        }
        if (!scopes_.empty()) {
            scopes_.back().push_back({name, previous});
        }
        locals_[name] = slot;
    }

    void if_statement() {
        expect("if");
        std::string else_label = label("else");
        std::string end_label = label("endif");
        expect("(");
        expr();
        expect(")");
        emit("jz " + else_label);
        scoped_statement();
        if (accept("else")) {
            emit("jmp " + end_label);
            emit_label(else_label);
            scoped_statement();
            emit_label(end_label);
        } else {
            emit_label(else_label);
        }
    }

    // match (value) { case a, b: expr; default: expr; }
    // the expression form leaves exactly one value on the stack. every case
    // jumps to the shared exit, and a default branch is mandatory.
    void match_expression() {
        expect("match");
        expect("(");
        expr();
        expect(")");
        std::uint16_t value = temp_slot();
        emit("store_local " + std::to_string(value));
        expect("{");
        std::string end = label("match_expr_end");
        bool saw_default = false;
        while (!accept("}")) {
            if (accept("case")) {
                std::string body = label("match_expr_body");
                std::string next = label("match_expr_next");
                while (true) {
                    emit("load_local " + std::to_string(value));
                    expr();
                    emit("eq");
                    emit("jnz " + body);
                    if (!accept(",")) {
                        break;
                    }
                }
                expect(":");
                emit("jmp " + next);
                emit_label(body);
                expr();
                expect(";");
                emit("jmp " + end);
                emit_label(next);
                continue;
            }
            if (accept("default")) {
                expect(":");
                expr();
                expect(";");
                expect("}");
                saw_default = true;
                break;
            }
            fail("expected case or default", peek());
        }
        if (!saw_default) {
            fail("match expression needs a default", peek());
        }
        emit_label(end);
    }

    // match (value) { case a, b: { ... } default: { ... } }
    // cases compare with == in source order and each body runs alone; there is
    // no fallthrough. default must come last and runs only when none matched.
    void match_statement() {
        expect("match");
        expect("(");
        expr();
        expect(")");
        std::uint16_t value = temp_slot();
        emit("store_local " + std::to_string(value));
        expect("{");
        std::string end = label("match_end");
        while (!accept("}")) {
            if (accept("case")) {
                std::string body = label("match_body");
                std::string after = label("match_next");
                while (true) {
                    emit("load_local " + std::to_string(value));
                    expr();
                    emit("eq");
                    emit("jnz " + body);
                    if (!accept(",")) {
                        break;
                    }
                }
                expect(":");
                emit("jmp " + after);
                emit_label(body);
                // each case ends with a jump to the shared exit, so one body
                // never falls through into the next by accident
                scoped_statement();
                emit("jmp " + end);
                emit_label(after);
                continue;
            }
            if (accept("default")) {
                expect(":");
                scoped_statement();
                emit("jmp " + end);
                expect("}");
                break;
            }
            fail("expected case or default", peek());
        }
        emit_label(end);
    }

    // try { ... } catch (e) { ... }
    // the exception value arrives on the operand stack at the catch label, so a
    // named catch stores it into a fresh local and a bare catch drops it.
    void try_statement() {
        expect("try");
        std::string handler = label("catch");
        std::string end = label("try_end");
        emit("try_begin " + handler);
        // the depth is bumped for the whole body, so a break leaving two nested
        // tries emits two try_end instructions on the way out
        ++try_depth_;
        scoped_statement();
        --try_depth_;
        emit("try_end");
        emit("jmp " + end);
        emit_label(handler);
        expect("catch");
        push_scope();
        bool bound = false;
        if (accept("(")) {
            if (!accept(")")) {
                const token& name = peek();
                if (name.kind != tk::ident) {
                    fail("expected catch variable", name);
                }
                std::uint16_t slot = slot_count_++;
                declare_user_local(name.text, slot, name);
                take();
                expect(")");
                store_local_value(slot);
                bound = true;
            }
        }
        if (!bound) {
            emit("pop");
        }
        scoped_statement();
        pop_scope();
        emit_label(end);
    }

    // an empty name picks the innermost loop. a named break or continue walks
    // outward until it finds a matching label.
    const loop_scope& find_loop(const std::string& name, const char* what,
                                const token& where) const {
        for (auto it = loops_.rbegin(); it != loops_.rend(); ++it) {
            if (name.empty() || it->name == name) {
                return *it;
            }
        }
        if (name.empty()) {
            fail(std::string(what) + " outside a loop", where);
        }
        fail("unknown loop label: " + name, where);
    }

    void while_statement(const std::string& name = "") {
        expect("while");
        std::string start = label("loop");
        std::string end = label("endloop");
        emit_label(start);
        expect("(");
        expr();
        expect(")");
        emit("jz " + end);
        loops_.push_back({end, start, try_depth_, name});
        scoped_statement();
        loops_.pop_back();
        emit("jmp " + start);
        emit_label(end);
    }

    // do { body } while (cond);  continue jumps to the condition test
    void do_while_statement(const std::string& name = "") {
        expect("do");
        std::string start = label("do");
        std::string test = label("dotest");
        std::string end = label("enddo");
        emit_label(start);
        loops_.push_back({end, test, try_depth_, name});
        scoped_statement();
        loops_.pop_back();
        emit_label(test);
        expect("while");
        expect("(");
        expr();
        expect(")");
        expect(";");
        emit("jnz " + start);
        emit_label(end);
    }

    // c style for, the step expression is parsed into its own buffer so it can
    // be emitted at the step label instead of before the body
    bool looks_like_for_in() const {
        if (peek().kind != tk::ident) {
            return false;
        }
        if (peek(1).kind == tk::ident && peek(1).text == "in") {
            return true;
        }
        return peek(1).kind == tk::punct && peek(1).text == "," &&
               peek(2).kind == tk::ident && peek(3).kind == tk::ident &&
               peek(3).text == "in";
    }

    void for_statement(const std::string& name = "") {
        expect("for");
        if (looks_like_for_in()) {
            for_in_statement(false, name);
            return;
        }
        expect("(");
        if (looks_like_for_in()) {
            for_in_statement(true, name);
            return;
        }
        push_scope();
        if (!accept(";")) {
            statement();
        }

        std::string start = label("for_test");
        std::string step = label("for_step");
        std::string end = label("for_end");

        emit_label(start);
        if (!accept(";")) {
            expr();
            expect(";");
            emit("jz " + end);
        }

        std::ostringstream step_buf;
        if (!accept(")")) {
            std::ostringstream* saved = body_;
            body_ = &step_buf;
            for_step();
            body_ = saved;
            expect(")");
        }

        loops_.push_back({end, step, try_depth_, name});
        scoped_statement();
        loops_.pop_back();

        emit_label(step);
        if (body_ == nullptr) {
            throw lang_error("internal: no output stream", 1, 1);
        }
        // the step was compiled into its own buffer and is pasted here, so the
        // increment runs after the body rather than before the first test
        *body_ << step_buf.str();
        emit("jmp " + start);
        emit_label(end);
        pop_scope();
    }

    // for (x in collection) walks lists and strings by index and maps by key
    // (iter_keys turns a map into a list of its keys first). the two name form
    // for (k, v in collection) uses iter_pairs and walks two entries per step,
    // giving insertion ordered keys for maps and index/element for lists.
    void for_in_statement(bool parens, const std::string& name = "") {
        push_scope();
        const token first = peek();
        if (first.kind != tk::ident) {
            fail("expected loop variable", first);
        }
        take();
        bool pair = false;
        token second;
        if (accept(",")) {
            second = peek();
            if (second.kind != tk::ident) {
                fail("expected loop variable", second);
            }
            take();
            pair = true;
        }
        expect("in");
        expr();
        if (parens) {
            expect(")");
        }
        std::uint16_t coll = temp_slot();
        emit("store_local " + std::to_string(coll));
        emit("load_local " + std::to_string(coll));
        emit(pair ? "iter_pairs" : "iter_keys");
        emit("store_local " + std::to_string(coll));

        std::uint16_t index = temp_slot();
        emit("push 0");
        emit("store_local " + std::to_string(index));

        std::uint16_t slot = slot_count_++;
        declare_user_local(first.text, slot, first);
        std::uint16_t value_slot = 0;
        if (pair) {
            value_slot = slot_count_++;
            declare_user_local(second.text, value_slot, second);
        }

        std::string start = label("forin_test");
        std::string step = label("forin_step");
        std::string end = label("forin_end");
        emit_label(start);
        emit("load_local " + std::to_string(index));
        emit("load_local " + std::to_string(coll));
        emit("len");
        emit("lt");
        emit("jz " + end);
        if (pair) {
            // key or index first
            emit("load_local " + std::to_string(coll));
            emit("load_local " + std::to_string(index));
            emit("load_index");
            store_local_value(slot);
            // then the value or element
            emit("load_local " + std::to_string(coll));
            emit("load_local " + std::to_string(index));
            emit("push 1");
            emit("add");
            emit("load_index");
            store_local_value(value_slot);
        } else {
            emit("load_local " + std::to_string(coll));
            emit("load_local " + std::to_string(index));
            emit("load_index");
            store_local_value(slot);
        }

        loops_.push_back({end, step, try_depth_, name});
        scoped_statement();
        loops_.pop_back();

        emit_label(step);
        emit("load_local " + std::to_string(index));
        emit("push " + std::to_string(pair ? 2 : 1));
        emit("add");
        emit("store_local " + std::to_string(index));
        emit("jmp " + start);
        emit_label(end);
        pop_scope();
    }

    void for_step() {
        if (looks_like_place_assignment()) {
            place_assignment(false);
            return;
        }
        if (simple_assignment(false)) {
            return;
        }
        expr();
        emit("pop");
    }

    void scoped_statement() {
        depth_guard guard(*this);
        push_scope();
        if (accept("{")) {
            predeclare_local_functions();
            while (!accept("}")) {
                if (peek().kind == tk::end) {
                    fail("unterminated block", peek());
                }
                statement();
            }
        } else {
            statement();
        }
        pop_scope();
    }

    // the stack holds the current value on entry. keep it when its truthiness
    // already decides the result, otherwise evaluate the right side lazily.
    void logical_assign_tail(const std::string& op) {
        std::string keep = label(op == "&&=" ? "and_assign_keep" : "or_assign_keep");
        std::string done = label(op == "&&=" ? "and_assign_end" : "or_assign_end");
        emit("dup");
        if (op == "&&=") {
            emit("jz " + keep);
        } else {
            emit("jnz " + keep);
        }
        emit("pop");
        expr();
        emit("jmp " + done);
        emit_label(keep);
        emit_label(done);
    }

    // the stack holds one value on entry. leave that value when it is not
    // null, otherwise compile and use expr() as a lazy fallback.
    void coalesce_tail() {
        std::string keep = label("coalesce_keep");
        std::string done = label("coalesce_end");
        emit("dup");
        emit("push_null");
        emit("eq");
        emit("jz " + keep);
        emit("pop");
        expr();
        emit("jmp " + done);
        emit_label(keep);
        emit_label(done);
    }

    void expr() {
        depth_guard guard(*this);
        binary(1);
        // a ?? b yields a unless a is null; b stays lazy
        if (accept("??")) {
            coalesce_tail();
            return;
        }
        // cond ? a : b, lowest precedence and right associative
        if (accept("?")) {
            std::string otherwise = label("tern_else");
            std::string done = label("tern_end");
            emit("jz " + otherwise);
            expr();
            expect(":");
            emit("jmp " + done);
            emit_label(otherwise);
            expr();
            emit_label(done);
        }
    }

    static int precedence(const std::string& op) {
        if (op == "||") return 1;
        if (op == "&&") return 2;
        if (op == "|") return 3;
        if (op == "^") return 4;
        if (op == "&") return 5;
        if (op == "==" || op == "!=") return 6;
        if (op == "<" || op == "<=" || op == ">" || op == ">=") return 7;
        if (op == "<<" || op == ">>") return 8;
        if (op == "..") return 8;
        if (op == "+" || op == "-") return 9;
        if (op == "*" || op == "/" || op == "%") return 10;
        return 0;
    }

    static const char* mnemonic(const std::string& op) {
        if (op == "+") return "add";
        if (op == "-") return "sub";
        if (op == "*") return "mul";
        if (op == "/") return "div";
        if (op == "%") return "mod";
        if (op == "&") return "band";
        if (op == "|") return "bor";
        if (op == "^") return "bxor";
        if (op == "<<") return "shl";
        if (op == ">>") return "shr";
        if (op == "==") return "eq";
        if (op == "!=") return "ne";
        if (op == "<") return "lt";
        if (op == "<=") return "le";
        if (op == ">") return "gt";
        if (op == ">=") return "ge";
        return nullptr;
    }

    // the logical assignments keep their right side lazy, so they cannot reuse
    // an opcode the way the arithmetic compounds do.
    static bool logical_assignment(const std::string& op) {
        return op == "&&=" || op == "||=";
    }

    static const char* compound_mnemonic(const std::string& op) {
        if (op == "+=") return "add";
        if (op == "-=") return "sub";
        if (op == "*=") return "mul";
        if (op == "/=") return "div";
        if (op == "%=") return "mod";
        if (op == "&=") return "band";
        if (op == "|=") return "bor";
        if (op == "^=") return "bxor";
        if (op == "<<=") return "shl";
        if (op == ">>=") return "shr";
        return nullptr;
    }

    void binary(int min_prec) {
        depth_guard guard(*this);
        unary();
        while (true) {
            const token& op_tok = peek();
            bool membership = op_tok.kind == tk::ident && op_tok.text == "in";
            if (!membership && op_tok.kind != tk::punct) {
                break;
            }
            int prec = membership ? 7 : precedence(op_tok.text);
            if (prec < min_prec || prec == 0) {
                break;
            }
            std::string op = op_tok.text;
            take();

            if (membership) {
                binary(prec + 1);
                emit("contains");
                continue;
            }

            if (op == "..") {
                // half open range, the same list that range(a, b) produces
                binary(prec + 1);
                emit("call_native " + escape_string("range") + " 2");
                continue;
            }

            if (op == "&&" || op == "||") {
                std::string branch = label(op == "&&" ? "and_false" : "or_true");
                std::string end = label("logic_end");
                if (op == "&&") {
                    emit("jz " + branch);
                    binary(prec + 1);
                    emit("jz " + branch);
                    emit("push 1");
                    emit("jmp " + end);
                    emit_label(branch);
                    emit("push 0");
                } else {
                    emit("jnz " + branch);
                    binary(prec + 1);
                    emit("jnz " + branch);
                    emit("push 0");
                    emit("jmp " + end);
                    emit_label(branch);
                    emit("push 1");
                }
                emit_label(end);
                continue;
            }

            binary(prec + 1);
            const char* m = mnemonic(op);
            if (m == nullptr) {
                fail("bad operator: " + op, op_tok);
            }
            emit(m);
        }
    }

    void unary() {
        depth_guard guard(*this);
        if (peek().kind == tk::punct &&
            (peek().text == "++" || peek().text == "--")) {
            const token op = peek();
            take();
            mutation_expression(op, true);
            return;
        }
        if (accept("-")) {
            unary();
            emit("neg");
            return;
        }
        if (accept("+")) {
            unary();
            return;
        }
        if (accept("!")) {
            unary();
            emit("lnot");
            return;
        }
        if (accept("~")) {
            unary();
            emit("push -1");
            emit("bxor");
            return;
        }
        postfix();
    }

    // called just after '[' has been taken. a colon at bracket depth zero means
    // this is a slice, so the container needs a temporary for its length. plain
    // indexing keeps the old code path and pays no extra slot or instruction.
    bool bracket_has_colon() const {
        int paren = 0;
        int bracket = 0;
        int brace = 0;
        for (std::size_t i = pos_; i < toks_.size(); ++i) {
            const token& t = toks_[i];
            if (t.kind == tk::interp_open) {
                ++brace;
                continue;
            }
            if (t.kind == tk::interp_close) {
                --brace;
                continue;
            }
            if (t.kind != tk::punct) {
                continue;
            }
            if (t.text == "(") {
                ++paren;
            } else if (t.text == ")") {
                --paren;
            } else if (t.text == "[") {
                ++bracket;
            } else if (t.text == "]") {
                if (paren == 0 && bracket == 0 && brace == 0) {
                    return false;
                }
                --bracket;
            } else if (t.text == "{") {
                ++brace;
            } else if (t.text == "}") {
                --brace;
            } else if (t.text == ":" && paren == 0 && bracket == 0 &&
                       brace == 0) {
                return true;
            }
        }
        return false;
    }

    void postfix() {
        // postfix ++/-- needs the assignable place before any value is read, so
        // it is recognized here rather than after primary() has emitted code.
        if (const token* op = mutation_operator()) {
            mutation_expression(*op, false);
            return;
        }
        primary();
        while (true) {
            if (accept("[")) {
                if (!bracket_has_colon()) {
                    expr();
                    expect("]");
                    emit("load_index");
                    continue;
                }
                // keep the container in a temporary so a slice can ask for its
                // length after the bounds have been evaluated. a ternary in a
                // plain index can also land here, then the fallback below just
                // emits load_index with the extra slot.
                std::uint16_t source = temp_slot();
                emit("store_local " + std::to_string(source));
                emit("load_local " + std::to_string(source));
                if (accept(":")) {
                    emit("push 0");
                    if (accept("]")) {
                        emit("load_local " + std::to_string(source));
                        emit("len");
                    } else {
                        expr();
                        expect("]");
                    }
                    emit("str_slice");
                    continue;
                }
                expr();
                if (accept(":")) {
                    if (accept("]")) {
                        emit("load_local " + std::to_string(source));
                        emit("len");
                    } else {
                        expr();
                        expect("]");
                    }
                    emit("str_slice");
                    continue;
                }
                expect("]");
                emit("load_index");
                continue;
            }
            // any expression that evaluates to a function value can be called,
            // including a parenthesized literal or a field read.
            if (accept("(")) {
                std::uint32_t argc = 0;
                if (!accept(")")) {
                    while (true) {
                        expr();
                        ++argc;
                        if (accept(")")) {
                            break;
                        }
                        if (comma_then_close(")")) {
                            break;
                        }
                    }
                }
                emit("call_value " + std::to_string(argc));
                continue;
            }
            if (peek().kind == tk::punct && peek().text == "." &&
                peek(1).kind == tk::ident) {
                take();
                const token& member = peek();
                std::string name = member.text;
                take();
                if (accept("(")) {
                    std::uint32_t argc = 0;
                    if (!accept(")")) {
                        while (true) {
                            expr();
                            ++argc;
                            if (accept(")")) {
                                break;
                            }
                            if (comma_then_close(")")) {
                                break;
                            }
                        }
                    }
                    emit("call_member " + escape_string(name) + " " +
                         std::to_string(argc));
                } else {
                    emit("load_field " + escape_string(name));
                }
                continue;
            }
            break;
        }
    }

    // after a comma in a comma separated list, a closing token is a valid end.
    // this makes trailing commas harmless in list literals and argument lists.
    bool comma_then_close(const char* close) {
        expect(",");
        return accept(close);
    }

    // an interpolated string is just literal chunks joined with the values of
    // ${...} expressions. the lexer keeps the chunks and the expression tokens
    // adjacent, so this stays ordinary bytecode with no runtime support.
    void interpolated_string() {
        emit("push_string " + escape_string(peek().text));
        take();
        while (peek().kind == tk::interp_open) {
            take();
            // format uses the same value formatter as println, so records,
            // lists and maps can be interpolated too
            emit("push_string " + escape_string("{}"));
            expr();
            emit("call_native " + escape_string("format") + " 2");
            if (peek().kind != tk::interp_close) {
                fail("expected } after interpolation expression", peek());
            }
            take();
            emit("str_concat");
            if (peek().kind != tk::string) {
                fail("expected a string chunk after interpolation", peek());
            }
            emit("push_string " + escape_string(peek().text));
            take();
            emit("str_concat");
        }
    }

    void primary() {
        depth_guard guard(*this);
        const token& t = peek();
        if (t.kind == tk::string && peek(1).kind == tk::interp_open) {
            interpolated_string();
            return;
        }
        if (t.kind == tk::ident && t.text == "match" &&
            peek(1).kind == tk::punct && peek(1).text == "(") {
            match_expression();
            return;
        }
        if (t.kind == tk::number) {
            take();
            if (t.is_real) {
                emit("push_real " + t.text);
            } else {
                emit("push " + std::to_string(t.number));
            }
            return;
        }
        if (t.kind == tk::string) {
            take();
            emit("push_string " + escape_string(t.text));
            return;
        }
        if (t.kind == tk::punct && t.text == "(") {
            take();
            expr();
            expect(")");
            return;
        }
        if (t.kind == tk::punct && t.text == "[") {
            take();
            std::uint32_t count = 0;
            if (!accept("]")) {
                while (true) {
                    expr();
                    ++count;
                    if (accept("]")) {
                        break;
                    }
                    if (comma_then_close("]")) {
                        break;
                    }
                }
            }
            emit("new_list " + std::to_string(count));
            return;
        }
        if (t.kind == tk::punct && t.text == "{") {
            take();
            emit("new_map");
            if (!accept("}")) {
                while (true) {
                    expr();
                    expect(":");
                    expr();
                    emit("map_set");
                    if (accept("}")) {
                        break;
                    }
                    if (comma_then_close("}")) {
                        break;
                    }
                }
            }
            return;
        }
        if (t.kind == tk::ident && t.text == "fn") {
            take();
            parse_lambda();
            return;
        }
        if (t.kind == tk::ident) {
            std::string name = t.text;
            take();
            if (name == "true") {
                emit("push 1");
                return;
            }
            if (name == "false") {
                emit("push 0");
                return;
            }
            if (name == "null") {
                emit("push_null");
                return;
            }
            std::string type_target;
            auto local_type = local_types_.find(name);
            if (local_type != local_types_.end()) {
                type_target = local_type->second.name;
            } else {
                auto imported_type = visible_types_.find(name);
                if (imported_type != visible_types_.end()) {
                    type_target = imported_type->second;
                }
            }
            var_ref ref;
            bool is_variable = try_lookup_var(name, ref);
            // net.listen(...) is shorthand for net_listen(...). this only
            // applies when "net" is not a real binding, so a local with that
            // name keeps its field access instead of turning into a native.
            if (!is_variable && type_target.empty() &&
                local_functions_.count(name) == 0 &&
                visible_functions_.count(name) == 0 &&
                peek().kind == tk::punct && peek().text == "." &&
                peek(1).kind == tk::ident) {
                const std::string member = peek(1).text;
                const std::string combined = name + "_" + member;
                if (const native_entry* native = native_by_name(combined)) {
                    take();
                    take();
                    if (accept("(")) {
                        std::uint32_t argc = 0;
                        if (!accept(")")) {
                            while (true) {
                                expr();
                                ++argc;
                                if (accept(")")) {
                                    break;
                                }
                                if (comma_then_close(")")) {
                                    break;
                                }
                            }
                        }
                        if (!native_accepts(*native, argc)) {
                            fail("wrong number of arguments for " + combined,
                                 t);
                        }
                        emit("call_native " + escape_string(combined) + " " +
                             std::to_string(argc));
                    } else {
                        emit("make_function " +
                             escape_string(native_target(*native)));
                    }
                    return;
                }
            }
            if (accept("(")) {
                if (is_variable) {
                    emit_load_var(ref);
                    std::uint32_t argc = 0;
                    if (!accept(")")) {
                        while (true) {
                            expr();
                            ++argc;
                            if (accept(")")) {
                                break;
                            }
                            if (comma_then_close(")")) {
                                break;
                            }
                        }
                    }
                    emit("call_value " + std::to_string(argc));
                    return;
                }
                if (!type_target.empty()) {
                    construct(type_target, t);
                } else {
                    call(name, t);
                }
                return;
            }
            if (is_variable) {
                emit_load_var(ref);
                return;
            }
            if (!type_target.empty()) {
                fail("type used as a value: " + name, t);
            }
            if (const builtin_value_info* info = builtin_value_info_for(name)) {
                emit("make_function " +
                     escape_string(builtin_target(name, *info)));
                return;
            }
            if (const native_entry* native = native_by_name(name)) {
                emit("make_function " + escape_string(native_target(*native)));
                return;
            }
            if (local_functions_.count(name) == 0 &&
                visible_functions_.count(name) == 0) {
                fail("unknown variable: " + name, t);
            }
            emit("make_function " + escape_string(function_target(name, t)));
            return;
        }
        fail(std::string("expected an expression, got ") + token_name(t.kind), t);
    }

    // fn (a, b) { ... } compiles to a hidden function plus a closure object.
    // the closure stores the cells of the locals it captures, so the closure
    // and the enclosing frame keep mutating the same bindings.
    // a named local function reuses the literal form but gets a stable symbol
    // so a debugger and disassembly read better than a synthetic id.
    void parse_lambda(const std::string& named = "") {
        depth_guard guard(*this);
        const token& where = peek();
        std::string local_name;
        if (named.empty()) {
            local_name = "__vx_lambda_" + std::to_string(++lambda_id_);
        } else {
            local_name = sanitize(named) + "_" + std::to_string(++lambda_id_);
        }
        std::string mangled = mangle(local_name);

        auto body = std::make_unique<std::ostringstream>();

        auto saved_body = body_;
        auto saved_locals = std::move(locals_);
        auto saved_scopes = std::move(scopes_);
        auto saved_captures = std::move(captures_);
        auto saved_capture_index = std::move(capture_index_);
        std::uint16_t saved_slots = slot_count_;
        std::uint16_t saved_arity = arity_;
        std::string saved_prefix = prefix_;
        auto saved_loops = std::move(loops_);
        auto saved_defers = std::move(defers_);
        defers_.clear();
        std::size_t saved_try = try_depth_;
        bool saved_box_locals = box_locals_;
        auto saved_boxed_slots = std::move(boxed_slots_);
        auto saved_predeclared = std::move(predeclared_slots_);
        auto saved_slot_types = std::move(slot_types_);
        std::string saved_return_type = current_return_type_;

        outer_.push_back(
            outer_frame{&saved_locals, &saved_captures, &saved_capture_index});
        locals_.clear();
        scopes_.clear();
        captures_.clear();
        capture_index_.clear();
        slot_types_.clear();
        body_ = body.get();
        // slot zero is the closure itself, user parameters follow it
        slot_count_ = 1;
        arity_ = 1;
        prefix_ = label_prefix() + sanitize(local_name);
        loops_.clear();
        try_depth_ = 0;
        push_scope();

        expect("(");
        std::vector<std::string> param_types;
        std::uint16_t min_arity = 0;
        bool saw_default = false;
        if (!accept(")")) {
            while (true) {
                const token& p = peek();
                if (p.kind != tk::ident) {
                    fail("expected parameter name", p);
                }
                std::uint16_t slot = slot_count_++;
                declare_local(p.text, slot, p);
                ++arity_;
                take();
                std::string annotation_text;
                if (accept(":")) {
                    annotation_text = annotation();
                }
                const bool has_default = accept("=");
                if (saw_default && !has_default) {
                    fail("parameters after a default need a default", p);
                }
                if (has_default) {
                    if (!saw_default) {
                        min_arity = static_cast<std::uint16_t>(arity_ - 1);
                        saw_default = true;
                    }
                    std::string skip = label("default");
                    emit("load_local " + std::to_string(slot));
                    emit("push_null");
                    emit("eq");
                    emit("jz " + skip);
                    expr();
                    emit("store_local " + std::to_string(slot));
                    emit_label(skip);
                }
                param_types.push_back(std::move(annotation_text));
                if (accept(")")) {
                    break;
                }
                if (comma_then_close(")")) {
                    break;
                }
            }
        }
        std::string return_type;
        if (accept(":")) {
            return_type = annotation();
        }

        expect("{");
        current_return_type_ = return_type;
        for (std::size_t i = 0; i < param_types.size(); ++i) {
            if (param_types[i].empty()) {
                continue;
            }
            emit("load_local " + std::to_string(i + 1));
            emit("check_type " + escape_string(param_types[i]));
        }
        box_locals_ = body_contains_lambda();
        boxed_slots_.clear();
        predeclared_slots_.clear();
        if (box_locals_) {
            for (std::uint16_t i = 1; i < arity_; ++i) {
                box_parameter(i);
            }
        }
        predeclare_local_functions();
        while (!accept("}")) {
            if (peek().kind == tk::end) {
                fail("unterminated function literal", peek());
            }
            statement();
        }
        emit("push_null");
        if (!current_return_type_.empty()) {
            emit("check_type " + escape_string(current_return_type_));
        }
        emit("ret");

        std::uint16_t defer_exception_slot =
            defers_.empty() ? 0 : temp_slot();
        std::string function_body =
            defers_.empty() ? body->str()
                            : finish_defer_body(body->str(), prefix_,
                                                defer_exception_slot);

        fn_out f;
        f.name = mangled;
        f.arity = arity_;
        f.min_arity = saw_default ? min_arity : arity_;
        f.locals = static_cast<std::uint16_t>(slot_count_ - arity_);
        f.body = std::move(function_body);
        f.param_types.push_back(std::string());
        for (const auto& type : param_types) {
            f.param_types.push_back(type);
        }
        f.return_type = return_type;
        funcs_.push_back(std::move(f));

        std::vector<std::string> captured = captures_;

        outer_.pop_back();
        locals_ = std::move(saved_locals);
        scopes_ = std::move(saved_scopes);
        captures_ = std::move(saved_captures);
        capture_index_ = std::move(saved_capture_index);
        slot_count_ = saved_slots;
        arity_ = saved_arity;
        prefix_ = saved_prefix;
        loops_ = std::move(saved_loops);
        defers_ = std::move(saved_defers);
        try_depth_ = saved_try;
        box_locals_ = saved_box_locals;
        boxed_slots_ = std::move(saved_boxed_slots);
        predeclared_slots_ = std::move(saved_predeclared);
        slot_types_ = std::move(saved_slot_types);
        current_return_type_ = saved_return_type;
        body_ = saved_body;

        for (const auto& name : captured) {
            var_ref ref = lookup_var(name, where);
            emit_load_var_address(ref);
        }
        emit("make_closure " + escape_string(mangled) + " " +
             std::to_string(captured.size()));
    }

    void construct(const std::string& type_name, const token& where) {
        std::uint32_t argc = 0;
        if (!accept(")")) {
            while (true) {
                expr();
                ++argc;
                if (accept(")")) {
                    break;
                }
                if (comma_then_close(")")) {
                    break;
                }
            }
        }
        if (argc > 65535) {
            fail("too many constructor arguments", where);
        }
        emit("new_struct " + escape_string(type_name) + " " +
             std::to_string(argc));
    }

    void call(const std::string& name, const token& where) {
        std::uint32_t argc = 0;
        if (!accept(")")) {
            while (true) {
                expr();
                ++argc;
                if (accept(")")) {
                    break;
                }
                if (comma_then_close(")")) {
                    break;
                }
            }
        }

        auto need = [&](std::uint32_t n) {
            if (argc != n) {
                fail("wrong number of arguments for " + name, where);
            }
        };

        if (name == "print" || name == "println") {
            need(1);
            emit("print");
            emit("push_null");
            return;
        }
        if (name == "len") { need(1); emit("len"); return; }
        if (name == "push") { need(2); emit("list_push"); return; }
        if (name == "pop") { need(1); emit("list_pop"); return; }
        if (name == "insert") { need(3); emit("list_insert"); return; }
        if (name == "remove") { need(2); emit("list_remove"); return; }
        if (name == "map") { need(0); emit("new_map"); return; }
        if (name == "get") { need(2); emit("map_get"); return; }
        if (name == "set") { need(3); emit("map_set"); return; }
        if (name == "has") { need(2); emit("map_has"); return; }
        if (name == "del") { need(2); emit("map_delete"); return; }
        if (name == "maplen") { need(1); emit("map_len"); return; }
        if (name == "keys") { need(1); emit("map_keys"); return; }
        if (name == "values") { need(1); emit("map_values"); return; }
        if (name == "clear") { need(1); emit("map_clear"); return; }
        if (name == "getor") { need(3); emit("map_get_or"); return; }
        if (name == "upper") { need(1); emit("str_upper"); return; }
        if (name == "lower") { need(1); emit("str_lower"); return; }
        if (name == "trim") { need(1); emit("str_trim"); return; }
        if (name == "starts") { need(2); emit("str_starts"); return; }
        if (name == "ends") { need(2); emit("str_ends"); return; }
        if (name == "contains") { need(2); emit("str_contains"); return; }
        if (name == "replace") { need(3); emit("str_replace"); return; }
        if (name == "repeat") { need(2); emit("str_repeat"); return; }
        if (name == "chr") { need(1); emit("chr"); return; }
        if (name == "ord") { need(1); emit("ord"); return; }
        if (name == "str") { need(1); emit("to_string"); return; }
        if (name == "int") { need(1); emit("to_int"); return; }
        if (name == "float") { need(1); emit("to_real"); return; }
        if (name == "sqrt") { need(1); emit("sqrt"); return; }
        if (name == "pow") { need(2); emit("pow"); return; }
        if (name == "abs") { need(1); emit("abs"); return; }
        if (name == "min") { need(2); emit("min"); return; }
        if (name == "max") { need(2); emit("max"); return; }
        if (name == "floor") { need(1); emit("floor"); return; }
        if (name == "ceil") { need(1); emit("ceil"); return; }
        if (name == "round") { need(1); emit("round"); return; }
        if (name == "slice") { need(3); emit("str_slice"); return; }
        if (name == "find") { need(2); emit("str_find"); return; }
        if (name == "gc") { need(0); emit("gc"); emit("push_null"); return; }
        if (name == "assert") {
            need(1);
            emit("assert");
            return;
        }

        if (const native_entry* native = native_by_name(name)) {
            if (!native_accepts(*native, argc)) {
                fail("wrong number of arguments for " + name, where);
            }
            emit("call_native " + escape_string(name) + " " +
                 std::to_string(argc));
            return;
        }

        auto ext = extern_functions_.find(name);
        if (ext != extern_functions_.end()) {
            if (ext->second != static_cast<std::uint16_t>(argc)) {
                fail("wrong number of arguments for " + name, where);
            }
            emit("call_native " + escape_string(name) + " " +
                 std::to_string(argc));
            return;
        }

        emit("call " + function_target(name, where) + " " +
             std::to_string(argc));
    }

    std::vector<token> toks_;
    module_unit& unit_;
    std::string source_name_;
    std::string module_name_;
    std::string function_prefix_;
    std::uint32_t global_base_ = 0;
    bool lenient_types_ = false;
    bool require_main_ = false;
    std::unordered_map<std::string, std::string> local_functions_;
    std::unordered_map<std::string, std::string> visible_functions_;
    // extern fn name -> arity; emitted as call_native at call sites
    std::unordered_map<std::string, std::uint16_t> extern_functions_;
    std::unordered_map<std::string, std::string> visible_types_;
    std::unordered_map<std::string, type_out> local_types_;
    std::unordered_map<std::string, iface_out> interfaces_;
    std::unordered_map<std::string, bool> interface_declared_;
    std::unordered_map<std::string, bool> visible_interfaces_;
    std::unordered_map<std::uint16_t, std::string> slot_types_;
    std::unordered_map<std::uint16_t, std::string> global_types_;
    std::string current_return_type_;
    std::size_t pos_ = 0;
    std::size_t label_id_ = 0;
    std::size_t current_line_ = 0;

    std::unordered_map<std::string, std::uint16_t> globals_;
    std::uint32_t global_count_ = 0;
    bool has_globals_ = false;
    std::unique_ptr<std::ostringstream> init_body_;

    std::vector<fn_out> funcs_;

    // lexical chain for nested functions. each entry points at the local and
    // capture tables of one enclosing function, so a lambda can copy a value
    // out of any visible frame.
    struct outer_frame {
        std::unordered_map<std::string, std::uint16_t>* locals = nullptr;
        std::vector<std::string>* captures = nullptr;
        std::unordered_map<std::string, std::uint16_t>* capture_index = nullptr;
    };
    std::vector<std::string> captures_;
    std::unordered_map<std::string, std::uint16_t> capture_index_;
    std::vector<outer_frame> outer_;
    std::uint32_t lambda_id_ = 0;
    std::unordered_map<std::string, std::string> value_thunks_;
    std::uint32_t thunk_id_ = 0;

    std::ostringstream* body_ = nullptr;
    std::unordered_map<std::string, std::uint16_t> locals_;
    // each scope remembers the binding it shadowed so pop_scope can restore it
    std::vector<std::vector<std::pair<std::string, int>>> scopes_;
    std::uint16_t slot_count_ = 0;
    std::uint16_t arity_ = 0;
    // set while compiling a function that contains a function literal. every
    // user local in that function is boxed into a cell, and boxed_slots_
    // records which slot numbers hold cells.
    bool box_locals_ = false;
    std::unordered_set<std::uint16_t> boxed_slots_;
    // cells created by the block pre-scan. local_function reuses them instead
    // of creating a fresh binding, which keeps forward and mutual calls alive.
    std::unordered_set<std::uint16_t> predeclared_slots_;
    std::string prefix_;
    std::vector<loop_scope> loops_;
    std::vector<defer_call> defers_;
    std::size_t try_depth_ = 0;
    std::size_t parse_depth_ = 0;

    static constexpr std::size_t max_parse_depth = 512;
    struct depth_guard {
        parser& self;
        explicit depth_guard(parser& p) : self(p) {
            if (++self.parse_depth_ > max_parse_depth) {
                throw lang_error("expression nesting too deep",
                                 self.peek().line, self.peek().column);
            }
        }
        ~depth_guard() { --self.parse_depth_; }
    };
};

}
// well done guys
// ill stop here im tired
program compile_language(const std::string& source, const std::string& source_name,
                         bool require_main) {
    module_compile_context context;
    context.source_name = source_name;
    context.require_main = require_main;
    module_unit unit = compile_module(source, context);
    return link_module_units({std::move(unit)}, 0, source_name);
}

std::vector<builtin_signature> builtin_signatures() {
    std::vector<builtin_signature> out;
    for (const auto& entry : builtin_value_table()) {
        out.push_back({entry.first, entry.second.arity});
    }
    std::sort(out.begin(), out.end(),
              [](const builtin_signature& left, const builtin_signature& right) {
                  return left.name < right.name;
              });
    return out;
}

module_decls scan_module(const std::string& source) {
    std::vector<token> toks = lex(source);
    module_decls out;
    int depth = 0;
    for (std::size_t i = 0; i + 1 < toks.size(); ++i) {
        const token& t = toks[i];
        if (t.kind == tk::punct && t.text == "{") {
            ++depth;
            continue;
        }
        if (t.kind == tk::punct && t.text == "}") {
            if (depth > 0) {
                --depth;
            }
            continue;
        }
        if (depth != 0 || t.kind != tk::ident) {
            continue;
        }
        if (t.text == "import" && toks[i + 1].kind == tk::string) {
            out.imports.push_back(toks[i + 1].text);
        } else if (t.text == "type" && toks[i + 1].kind == tk::ident) {
            out.types.push_back(toks[i + 1].text);
        } else if (t.text == "interface" && toks[i + 1].kind == tk::ident) {
            out.interfaces.push_back(toks[i + 1].text);
        } else if (t.text == "fn" && toks[i + 1].kind == tk::ident) {
            // methods are not module level callable symbols
            if (i + 2 < toks.size() && toks[i + 2].kind == tk::punct &&
                toks[i + 2].text == ".") {
                continue;
            }
            out.functions.push_back(toks[i + 1].text);
        } else if (t.text == "extern" && i + 2 < toks.size() &&
                   toks[i + 1].kind == tk::ident && toks[i + 1].text == "fn" &&
                   toks[i + 2].kind == tk::ident) {
            out.functions.push_back(toks[i + 2].text);
        } else if (t.text == "var" && toks[i + 1].kind == tk::ident) {
            out.globals.push_back(toks[i + 1].text);
        }
    }
    return out;
}

module_unit compile_module(const std::string& source,
                           const module_compile_context& context) {
    module_unit unit;
    parser p(lex(source), unit, context);
    p.compile();
    return unit;
}

program link_module_units(std::vector<module_unit> units, std::size_t entry,
                          const std::string& program_name) {
    if (entry >= units.size()) {
        throw lang_error("module entry is out of range", 1, 1);
    }
    if (units[entry].main_function.empty()) {
        throw lang_error("missing main function", 1, 1);
    }

    std::uint32_t total_globals = 0;
    for (const auto& unit : units) {
        total_globals += unit.global_count;
    }

    std::ostringstream out;
    if (total_globals != 0) {
        out << ".globals " << total_globals << "\n";
    }
    out << ".name " << escape_string(program_name) << "\n";

    // record metadata goes before any code so every new_struct, load_field and
    // call_method name resolves while the assembler encodes instructions
    //
    // interface methods are member names too. a module that only consumes an
    // interface still has to resolve call_member for it, even when no local
    // record implements the method, so the names are interned up front.
    for (const auto& unit : units) {
        for (const auto& iface : unit.interfaces) {
            for (const auto& method : iface.methods) {
                out << ".member " << escape_string(method.name) << "\n";
            }
        }
    }
    for (const auto& unit : units) {
        for (const auto& type : unit.types) {
            out << ".struct " << escape_string(type.name) << " "
                << type.fields.size();
            for (const auto& field : type.fields) {
                out << " " << escape_string(field);
            }
            out << "\n";
            for (std::size_t i = 0; i < type.fields.size(); ++i) {
                if (i >= type.field_types.size() ||
                    type.field_types[i].empty()) {
                    continue;
                }
                out << ".fieldtype " << escape_string(type.name) << " " << i
                    << " " << escape_string(type.field_types[i]) << "\n";
            }
        }
    }
    for (const auto& unit : units) {
        for (const auto& type : unit.types) {
            for (const auto& method : type.methods) {
                out << ".method " << escape_string(type.name) << " "
                    << escape_string(method.first) << " " << method.second
                    << "\n";
            }
        }
    }

    // the wrapper is always the first function, vm::start uses it as entry
    out << ".function __vx_entry 0 0\n";
    for (const auto& unit : units) {
        if (unit.has_globals) {
            out << "    call " << unit.init_name << " 0\n";
            out << "    pop\n";
        }
    }
    out << "    call " << units[entry].main_function << " 0\n";
    out << "    ret\n";

    for (const auto& unit : units) {
        // every unit carries its own file name, so runtime errors can point at
        // the module that actually contains the failing line
        out << ".file " << escape_string(unit.source_name) << "\n";
        for (const auto& f : unit.functions) {
            out << ".function " << f.name << " " << f.arity << " " << f.locals
                << " " << f.min_arity << "\n";
            out << f.body;
        }
    }
    for (const auto& unit : units) {
        if (!unit.has_globals) {
            continue;
        }
        out << ".file " << escape_string(unit.source_name) << "\n";
        out << ".function " << unit.init_name << " 0 0\n";
        out << unit.init_body;
        out << "    push_null\n";
        out << "    ret\n";
    }

    // and here is the grand finale: everything above was just text. the labels,
    // the .line directives, every escaped string, all of it gets handed to the
    // assembler so the compiler can rediscover what it already knew.
    return assemble(out.str(), program_name);
}

}
