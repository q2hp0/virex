#include "bytecode/assembler.h"

#include "bytecode/opcode.h"
#include "common/error.h"
#include "stdlib/native/native.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace virex {

namespace {

struct instruction_text {
    op code = op::nop;
    std::string label;
    std::string str;
    std::int64_t imm = 0;
    std::uint64_t num = 0;
    std::uint16_t a = 0;
    std::uint16_t b = 0;
};

struct item {
    std::uint32_t offset = 0;
    std::size_t line = 0;
    std::size_t src_line = 0;
    std::uint32_t src_file = 0;
    std::string text;
};

// leading and trailing whitespace is stripped here so every later split can
// assume the first character is real
std::string trim(const std::string& s) {
    std::size_t a = 0;
    while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) {
        ++a;
    }
    std::size_t b = s.size();
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) {
        --b;
    }
    return s.substr(a, b - a);
}

// the quoted flag keeps a semicolon inside a string from starting a comment,
// which happens more often than you would hope
std::string strip_comment(const std::string& s) {
    bool quoted = false;
    bool escape = false;
    for (std::size_t i = 0; i < s.size(); ++i) {
        char c = s[i];
        if (escape) {
            escape = false;
            continue;
        }
        if (quoted && c == '\\') {
            escape = true;
            continue;
        }
        if (c == '"') {
            quoted = !quoted;
            continue;
        }
        if (!quoted && (c == ';' || c == '#')) {
            return s.substr(0, i);
        }
    }
    return s;
}

// a quoted token keeps its spaces, so this cannot be a plain stream extraction
std::vector<std::string> split_words(const std::string& s, std::size_t line) {
    std::vector<std::string> out;
    std::size_t i = 0;
    while (i < s.size()) {
        while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) {
            ++i;
        }
        if (i == s.size()) {
            break;
        }
        std::size_t start = i;
        if (s[i] == '"') {
            ++i;
            bool escape = false;
            while (i < s.size()) {
                char c = s[i++];
                if (escape) {
                    escape = false;
                } else if (c == '\\') {
                    escape = true;
                } else if (c == '"') {
                    break;
                }
            }
            if (i > s.size() || s[i - 1] != '"') {
                throw asm_error("unterminated string", line);
            }
        } else {
            while (i < s.size() && !std::isspace(static_cast<unsigned char>(s[i]))) {
                ++i;
            }
        }
        out.push_back(s.substr(start, i - start));
    }
    return out;
}

// base zero lets the same literal be decimal, hex or octal, and trailing junk
// is refused on purpose
std::uint64_t parse_u64(const std::string& s, std::size_t line) {
    if (s.empty() || s[0] == '-') {
        throw asm_error("expected unsigned number", line);
    }
    try {
        std::size_t used = 0;
        unsigned long long v = std::stoull(s, &used, 0);
        if (used != s.size()) {
            throw std::invalid_argument("trailing");
        }
        return static_cast<std::uint64_t>(v);
    } catch (const std::exception&) {
        throw asm_error("bad number: " + s, line);
    }
}

std::int64_t parse_i64(const std::string& s, std::size_t line) {
    try {
        std::size_t used = 0;
        long long v = std::stoll(s, &used, 0);
        if (used != s.size()) {
            throw std::invalid_argument("trailing");
        }
        return static_cast<std::int64_t>(v);
    } catch (const std::exception&) {
        throw asm_error("bad number: " + s, line);
    }
}

// reals are stored as raw bits because every immediate field in the encoding
// is eight bytes wide
std::uint64_t parse_real_bits(const std::string& s, std::size_t line) {
    char* stop = nullptr;
    double d = std::strtod(s.c_str(), &stop);
    if (stop == nullptr || *stop != '\0' || !std::isfinite(d)) {
        throw asm_error("bad real: " + s, line);
    }
    std::uint64_t bits = 0;
    std::memcpy(&bits, &d, sizeof(bits));
    return bits;
}

// dont edit its work
std::uint16_t parse_u16(const std::string& s, std::size_t line) {
    std::uint64_t v = parse_u64(s, line);
    if (v > std::numeric_limits<std::uint16_t>::max()) {
        throw asm_error("value does not fit in 16 bits", line);
    }
    return static_cast<std::uint16_t>(v);
}

// ask someone else
std::uint32_t parse_u32(const std::string& s, std::size_t line) {
    std::uint64_t v = parse_u64(s, line);
    if (v > std::numeric_limits<std::uint32_t>::max()) {
        throw asm_error("value does not fit in 32 bits", line);
    }
    return static_cast<std::uint32_t>(v);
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

// i need a break
std::string parse_string(const std::string& token, std::size_t line) {
    if (token.size() < 2 || token.front() != '"' || token.back() != '"') {
        throw asm_error("expected a string literal", line);
    }
    std::string out;
    for (std::size_t i = 1; i + 1 < token.size(); ++i) {
        char c = token[i];
        if (c != '\\') {
            out.push_back(c);
            continue;
        }
        if (i + 1 >= token.size() - 1) {
            throw asm_error("bad escape", line);
        }
        char e = token[++i];
        switch (e) {
        case 'n': out.push_back('\n'); break;
        case 'r': out.push_back('\r'); break;
        case 't': out.push_back('\t'); break;
        case '0': out.push_back('\0'); break;
        case '\\': out.push_back('\\'); break;
        case '"': out.push_back('"'); break;
        case 'x': {
            if (i + 2 >= token.size() - 1) {
                throw asm_error("short hex escape", line);
            }
            int hi = hex_digit(token[++i]);
            int lo = hex_digit(token[++i]);
            if (hi < 0 || lo < 0) {
                throw asm_error("bad hex escape", line);
            }
            out.push_back(static_cast<char>((hi << 4) | lo));
            break;
        }
        default:
            throw asm_error("bad escape", line);
        }
    }
    return out;
}

instruction_text parse_instruction(const std::string& text, std::size_t line) {
    auto w = split_words(text, line);
    if (w.empty()) {
        throw asm_error("empty instruction", line);
    }
    instruction_text in;
    const std::string& m = w[0];
    auto strict = [&](std::size_t n) {
        if (w.size() != n) {
            throw asm_error("wrong operand count for " + m, line);
        }
    };

    if (m == "nop") { strict(1); in.code = op::nop; }
    else if (m == "push" || m == "push_int") {
        strict(2);
        in.code = op::push_int;
        in.imm = parse_i64(w[1], line);
    } else if (m == "push_null") {
        strict(1);
        in.code = op::push_null;
    } else if (m == "push_string") {
        strict(2);
        in.code = op::push_string;
        in.str = parse_string(w[1], line);
    } else if (m == "check_type") {
        strict(2);
        in.code = op::check_type;
        in.str = parse_string(w[1], line);
    } else if (m == "push_real") {
        strict(2);
        in.code = op::push_real;
        in.num = parse_real_bits(w[1], line);
    } else if (m == "push_real_bits") {
        // exact bits, including nan and inf, which strtod refuses
        strict(2);
        in.code = op::push_real;
        in.num = parse_u64(w[1], line);
    } else if (m == "pop") {
        strict(1);
        in.code = op::pop;
    } else if (m == "dup") {
        strict(1);
        in.code = op::dup;
    } else if (m == "swap") {
        strict(1);
        in.code = op::swap;
    } else if (m == "load_local" || m == "store_local" ||
               m == "load_global" || m == "store_global") {
        strict(2);
        in.a = parse_u16(w[1], line);
        if (m == "load_local") in.code = op::load_local;
        if (m == "store_local") in.code = op::store_local;
        if (m == "load_global") in.code = op::load_global;
        if (m == "store_global") in.code = op::store_global;
    } else if (m == "add" || m == "sub" || m == "mul" || m == "div" ||
               m == "mod" || m == "neg" || m == "band" || m == "bor" ||
               m == "bxor" || m == "shl" || m == "shr" || m == "eq" ||
               m == "ne" || m == "lt" || m == "le" || m == "gt" ||
               m == "ge" || m == "lnot") {
        strict(1);
        if (m == "add") in.code = op::add;
        if (m == "sub") in.code = op::sub;
        if (m == "mul") in.code = op::mul;
        if (m == "div") in.code = op::div;
        if (m == "mod") in.code = op::mod;
        if (m == "neg") in.code = op::neg;
        if (m == "band") in.code = op::band;
        if (m == "bor") in.code = op::bor;
        if (m == "bxor") in.code = op::bxor;
        if (m == "shl") in.code = op::shl;
        if (m == "shr") in.code = op::shr;
        if (m == "eq") in.code = op::eq;
        if (m == "ne") in.code = op::ne;
        if (m == "lt") in.code = op::lt;
        if (m == "le") in.code = op::le;
        if (m == "gt") in.code = op::gt;
        if (m == "ge") in.code = op::ge;
        if (m == "lnot") in.code = op::lnot;
    } else if (m == "jmp" || m == "jz" || m == "jnz" || m == "try_begin") {
        strict(2);
        in.label = w[1];
        if (m == "jmp") in.code = op::jmp;
        if (m == "jz") in.code = op::jz;
        if (m == "jnz") in.code = op::jnz;
        if (m == "try_begin") in.code = op::try_begin;
    } else if (m == "throw" || m == "try_end") {
        strict(1);
        if (m == "throw") in.code = op::throw_value;
        if (m == "try_end") in.code = op::try_end;
    } else if (m == "call") {
        strict(3);
        in.label = w[1];
        in.a = parse_u16(w[2], line);
        in.code = op::call;
    } else if (m == "ret") {
        strict(1);
        in.code = op::ret;
    } else if (m == "new_list") {
        strict(2);
        in.code = op::new_list;
        in.num = parse_u32(w[1], line);
    } else if (m == "new_struct") {
        strict(3);
        in.code = op::new_struct;
        in.str = parse_string(w[1], line);
        in.a = parse_u16(w[2], line);
    } else if (m == "load_field" || m == "store_field") {
        strict(2);
        in.str = parse_string(w[1], line);
        if (m == "load_field") in.code = op::load_field;
        if (m == "store_field") in.code = op::store_field;
    } else if (m == "call_method" || m == "call_native" || m == "call_member") {
        strict(3);
        in.str = parse_string(w[1], line);
        in.a = parse_u16(w[2], line);
        if (m == "call_method") in.code = op::call_method;
        if (m == "call_native") in.code = op::call_native;
        if (m == "call_member") in.code = op::call_member;
    } else if (m == "make_closure") {
        strict(3);
        in.str = parse_string(w[1], line);
        in.a = parse_u16(w[2], line);
        in.code = op::make_closure;
    } else if (m == "make_function") {
        strict(2);
        in.str = parse_string(w[1], line);
        in.code = op::make_function;
    } else if (m == "new_cell" || m == "load_cell" || m == "store_cell") {
        strict(1);
        if (m == "new_cell") in.code = op::new_cell;
        if (m == "load_cell") in.code = op::load_cell;
        if (m == "store_cell") in.code = op::store_cell;
    } else if (m == "load_capture" || m == "store_capture") {
        strict(2);
        in.a = parse_u16(w[1], line);
        if (m == "load_capture") in.code = op::load_capture;
        if (m == "store_capture") in.code = op::store_capture;
    } else if (m == "call_value") {
        strict(2);
        in.a = parse_u16(w[1], line);
        in.code = op::call_value;
    } else if (m == "load_index") {
        strict(1);
        in.code = op::load_index;
    } else if (m == "store_index") {
        strict(1);
        in.code = op::store_index;
    } else if (m == "len") {
        strict(1);
        in.code = op::len;
    } else if (m == "print") {
        strict(1);
        in.code = op::print;
    } else if (m == "gc") {
        strict(1);
        in.code = op::gc;
    } else if (m == "str_concat" || m == "str_slice" || m == "str_find" ||
               m == "to_string" || m == "to_int" || m == "to_real" ||
               m == "list_push" ||
               m == "list_pop" || m == "list_insert" || m == "list_remove" ||
               m == "new_map" || m == "map_get" || m == "map_set" ||
               m == "map_has" || m == "map_delete" || m == "map_len" ||
               m == "map_clear" || m == "map_keys" || m == "map_values" ||
               m == "map_get_or" || m == "iter_keys" || m == "iter_pairs" ||
               m == "contains" ||
               m == "str_upper" || m == "str_lower" || m == "str_trim" ||
               m == "str_starts" || m == "str_ends" || m == "str_contains" ||
               m == "str_replace" || m == "str_repeat" || m == "chr" ||
               m == "ord" || m == "assert" || m == "sqrt" || m == "pow" ||
               m == "abs" || m == "min" || m == "max" || m == "floor" ||
               m == "ceil" || m == "round") {
        strict(1);
        if (m == "str_concat") in.code = op::str_concat;
        if (m == "str_slice") in.code = op::str_slice;
        if (m == "str_find") in.code = op::str_find;
        if (m == "to_string") in.code = op::to_string;
        if (m == "to_int") in.code = op::to_int;
        if (m == "to_real") in.code = op::to_real;
        if (m == "list_push") in.code = op::list_push;
        if (m == "list_pop") in.code = op::list_pop;
        if (m == "list_insert") in.code = op::list_insert;
        if (m == "list_remove") in.code = op::list_remove;
        if (m == "new_map") in.code = op::new_map;
        if (m == "map_get") in.code = op::map_get;
        if (m == "map_set") in.code = op::map_set;
        if (m == "map_has") in.code = op::map_has;
        if (m == "map_delete") in.code = op::map_delete;
        if (m == "map_len") in.code = op::map_len;
        if (m == "map_clear") in.code = op::map_clear;
        if (m == "map_keys") in.code = op::map_keys;
        if (m == "map_values") in.code = op::map_values;
        if (m == "map_get_or") in.code = op::map_get_or;
        if (m == "iter_keys") in.code = op::iter_keys;
        if (m == "iter_pairs") in.code = op::iter_pairs;
        if (m == "contains") in.code = op::contains;
        if (m == "str_upper") in.code = op::str_upper;
        if (m == "str_lower") in.code = op::str_lower;
        if (m == "str_trim") in.code = op::str_trim;
        if (m == "str_starts") in.code = op::str_starts;
        if (m == "str_ends") in.code = op::str_ends;
        if (m == "str_contains") in.code = op::str_contains;
        if (m == "str_replace") in.code = op::str_replace;
        if (m == "str_repeat") in.code = op::str_repeat;
        if (m == "chr") in.code = op::chr;
        if (m == "ord") in.code = op::ord;
        if (m == "assert") in.code = op::assert_value;
        if (m == "sqrt") in.code = op::math_sqrt;
        if (m == "pow") in.code = op::math_pow;
        if (m == "abs") in.code = op::math_abs;
        if (m == "min") in.code = op::math_min;
        if (m == "max") in.code = op::math_max;
        if (m == "floor") in.code = op::math_floor;
        if (m == "ceil") in.code = op::math_ceil;
        if (m == "round") in.code = op::math_round;
    } else if (m == "halt") {
        strict(1);
        in.code = op::halt;
    } else {
        throw asm_error("unknown instruction: " + m, line);
    }
    return in;
}

// the width of each operand lives here rather than in the encoder, so the
// offset counting pass and the writing pass cannot disagree
std::uint32_t encoded_size(const instruction_text& in, std::size_t line) {
    switch (in.code) {
    case op::push_int: return 9;
    case op::push_real: return 9;
    case op::push_string:
    case op::check_type:
        if (in.str.size() > std::numeric_limits<std::uint32_t>::max()) {
            throw asm_error("string too long", line);
        }
        return static_cast<std::uint32_t>(5 + in.str.size());
    case op::load_local:
    case op::store_local:
    case op::load_global:
    case op::store_global:
        return 3;
    case op::jmp:
    case op::jz:
    case op::jnz:
    case op::try_begin:
        return 5;
    case op::call: return 5;
    case op::new_list: return 5;
    case op::new_struct: return 5;
    case op::load_field:
    case op::store_field: return 3;
    case op::call_method: return 5;
    case op::call_member: return 5;
    case op::call_native: return 5;
    case op::make_closure: return 5;
    case op::make_function: return 3;
    case op::load_capture:
    case op::store_capture: return 3;
    case op::call_value: return 3;
    default: return 1;
    }
}

void put_u16(std::vector<std::uint8_t>& code, std::uint32_t at, std::uint16_t v) {
    code[at] = static_cast<std::uint8_t>(v & 0xff);
    code[at + 1] = static_cast<std::uint8_t>((v >> 8) & 0xff);
}

// bytes go out least significant first, which is fine until somebody builds
// this on a big endian machine
void put_u32(std::vector<std::uint8_t>& code, std::uint32_t at, std::uint32_t v) {
    for (int i = 0; i < 4; ++i) {
        code[at + static_cast<std::uint32_t>(i)] =
            static_cast<std::uint8_t>((v >> (8 * i)) & 0xff);
    }
}

void put_u64(std::vector<std::uint8_t>& code, std::uint32_t at, std::uint64_t v) {
    for (int i = 0; i < 8; ++i) {
        code[at + static_cast<std::uint32_t>(i)] =
            static_cast<std::uint8_t>((v >> (8 * i)) & 0xff);
    }
}

// labels were resolved to absolute offsets during the first walk, so this pass
// only writes numbers into a buffer that is already the right size
// pls dont break
void encode_instruction(std::vector<std::uint8_t>& code,
                        std::uint32_t at,
                        const instruction_text& in,
                        const std::unordered_map<std::string, std::uint32_t>& labels,
                        const std::unordered_map<std::string, std::uint16_t>& funcs,
                        const std::unordered_map<std::string, std::uint16_t>& structs,
                        const std::vector<struct_info>& struct_infos,
                        const std::unordered_map<std::string, std::uint16_t>& members,
                        std::size_t line) {
    code[at] = static_cast<std::uint8_t>(in.code);
    switch (in.code) {
    case op::push_int:
        put_u64(code, at + 1, static_cast<std::uint64_t>(in.imm));
        break;
    case op::push_real:
        put_u64(code, at + 1, in.num);
        break;
    case op::push_string:
    case op::check_type: {
        put_u32(code, at + 1, static_cast<std::uint32_t>(in.str.size()));
        std::copy(in.str.begin(), in.str.end(), code.begin() + at + 5);
        break;
    }
    case op::load_local:
    case op::store_local:
    case op::load_global:
    case op::store_global:
        put_u16(code, at + 1, in.a);
        break;
    case op::jmp:
    case op::jz:
    case op::jnz:
    case op::try_begin: {
        auto it = labels.find(in.label);
        if (it == labels.end()) {
            throw asm_error("unknown label: " + in.label, line);
        }
        put_u32(code, at + 1, it->second);
        break;
    }
    case op::call: {
        auto it = funcs.find(in.label);
        if (it == funcs.end()) {
            throw asm_error("unknown function: " + in.label, line);
        }
        put_u16(code, at + 1, it->second);
        put_u16(code, at + 3, in.a);
        break;
    }
    case op::new_list:
        put_u32(code, at + 1, static_cast<std::uint32_t>(in.num));
        break;
    case op::new_struct: {
        auto it = structs.find(in.str);
        if (it == structs.end()) {
            throw asm_error("unknown struct: " + in.str, line);
        }
        if (struct_infos[it->second].fields.size() != in.a) {
            throw asm_error("new_struct field count mismatch: " + in.str,
                            line);
        }
        put_u16(code, at + 1, it->second);
        put_u16(code, at + 3, in.a);
        break;
    }
    case op::load_field:
    case op::store_field: {
        auto it = members.find(in.str);
        if (it == members.end()) {
            throw asm_error("unknown field: " + in.str, line);
        }
        put_u16(code, at + 1, it->second);
        break;
    }
    case op::call_method: {
        auto it = members.find(in.str);
        if (it == members.end()) {
            throw asm_error("unknown method: " + in.str, line);
        }
        put_u16(code, at + 1, it->second);
        put_u16(code, at + 3, in.a);
        break;
    }
    case op::call_member: {
        auto it = members.find(in.str);
        if (it == members.end()) {
            throw asm_error("unknown member: " + in.str, line);
        }
        put_u16(code, at + 1, it->second);
        put_u16(code, at + 3, in.a);
        break;
    }
    case op::call_native: {
        int id = native_id(in.str);
        if (id < 0) {
            throw asm_error("unknown native: " + in.str, line);
        }
        put_u16(code, at + 1, static_cast<std::uint16_t>(id));
        put_u16(code, at + 3, in.a);
        break;
    }
    case op::make_closure: {
        auto it = funcs.find(in.str);
        if (it == funcs.end()) {
            throw asm_error("unknown closure body: " + in.str, line);
        }
        put_u16(code, at + 1, it->second);
        put_u16(code, at + 3, in.a);
        break;
    }
    case op::make_function: {
        auto it = funcs.find(in.str);
        if (it == funcs.end()) {
            throw asm_error("unknown function value: " + in.str, line);
        }
        put_u16(code, at + 1, it->second);
        break;
    }
    case op::load_capture:
    case op::store_capture:
        put_u16(code, at + 1, in.a);
        break;
    case op::call_value:
        put_u16(code, at + 1, in.a);
        break;
    default:
        break;
    }
}

}

// null seed means a plain assembly from scratch. a seed is the program being
// patched: its code, tables and symbol names stay, and new code lands after it
program assemble_impl(const std::string& source, const std::string& source_name,
                      const program* seed) {
    std::vector<item> items;
    std::unordered_map<std::string, std::uint32_t> labels;
    std::unordered_map<std::string, std::uint16_t> funcs;
    std::vector<function_info> functions;
    std::vector<struct_info> structs;
    std::unordered_map<std::string, std::uint16_t> struct_ids;
    std::vector<std::string> members;
    std::unordered_map<std::string, std::uint16_t> member_ids;

    struct pending_method {
        std::uint16_t type = 0;
        std::string name;
        std::string fn;
    };
    std::vector<pending_method> pending_methods;

    // the patch has to resolve every name the target already knows, or a call
    // to a function it does not touch becomes an unknown symbol
    if (seed != nullptr) {
        functions = seed->functions;
        structs = seed->structs;
        members = seed->members;
        for (std::size_t i = 0; i < functions.size(); ++i) {
            funcs[functions[i].name] = static_cast<std::uint16_t>(i);
            labels[functions[i].name] = functions[i].entry;
        }
        for (std::size_t i = 0; i < structs.size(); ++i) {
            struct_ids[structs[i].name] = static_cast<std::uint16_t>(i);
        }
        for (std::size_t i = 0; i < members.size(); ++i) {
            member_ids[members[i]] = static_cast<std::uint16_t>(i);
        }
    }
    // a name may be redefined once by this patch, but never twice
    std::unordered_map<std::string, bool> defined_here;
    std::unordered_map<std::string, bool> declared_labels;

    auto add_member = [&](const std::string& name, std::size_t line) {
        auto it = member_ids.find(name);
        if (it != member_ids.end()) {
            return it->second;
        }
        if (members.size() >= std::numeric_limits<std::uint16_t>::max()) {
            throw asm_error("too many member names", line);
        }
        std::uint16_t id = static_cast<std::uint16_t>(members.size());
        members.push_back(name);
        member_ids[name] = id;
        return id;
    };
    std::uint32_t code_size =
        seed != nullptr ? static_cast<std::uint32_t>(seed->code.size()) : 0;
    std::int32_t current = -1;
    std::uint32_t global_count = seed != nullptr ? seed->global_count : 0;
    std::uint32_t source_line = 0;
    std::vector<std::string> files = seed != nullptr ? seed->files
                                                     : std::vector<std::string>{};
    std::uint32_t source_file = 0;
    auto intern_file = [&](const std::string& path) {
        for (std::size_t i = 0; i < files.size(); ++i) {
            if (files[i] == path) {
                return static_cast<std::uint32_t>(i);
            }
        }
        files.push_back(path);
        return static_cast<std::uint32_t>(files.size() - 1);
    };
    bool saw_globals = false;
    std::string program_name = seed != nullptr ? seed->name : source_name;

    std::istringstream input(source);
    std::string raw;
    std::size_t line = 0;
    while (std::getline(input, raw)) {
        ++line;
        std::string text = trim(strip_comment(raw));
        if (text.empty()) {
            continue;
        }

        if (text[0] == '.') {
            auto w = split_words(text, line);
            if (w[0] == ".globals") {
                if (w.size() != 2) {
                    throw asm_error(".globals takes one number", line);
                }
                if (saw_globals) {
                    throw asm_error("duplicate .globals", line);
                }
                // a patch can ask for more globals but not fewer: the target's
                // existing instructions still address the old slots
                std::uint32_t declared = parse_u32(w[1], line);
                global_count = std::max(global_count, declared);
                saw_globals = true;
            } else if (w[0] == ".name") {
                if (w.size() != 2) {
                    throw asm_error(".name takes one string", line);
                }
                program_name = parse_string(w[1], line);
            } else if (w[0] == ".line") {
                if (w.size() != 2) {
                    throw asm_error(".line takes one number", line);
                }
                source_line = parse_u32(w[1], line);
            } else if (w[0] == ".file") {
                if (w.size() != 2) {
                    throw asm_error(".file takes one string", line);
                }
                source_file = intern_file(parse_string(w[1], line));
            } else if (w[0] == ".struct") {
                if (w.size() < 3) {
                    throw asm_error(".struct name field_count fields...", line);
                }
                std::string name = parse_string(w[1], line);
                std::uint32_t count = parse_u32(w[2], line);
                if (count > std::numeric_limits<std::uint16_t>::max()) {
                    throw asm_error("too many fields", line);
                }
                if (w.size() != 3 + count) {
                    throw asm_error(".struct field count mismatch", line);
                }
                if (struct_ids.count(name) != 0) {
                    throw asm_error("duplicate struct: " + name, line);
                }
                struct_info info;
                info.name = name;
                info.fields.reserve(count);
                for (std::uint32_t i = 0; i < count; ++i) {
                    std::string field = parse_string(w[3 + i], line);
                    for (const auto& seen : info.fields) {
                        if (seen == field) {
                            throw asm_error("duplicate field: " + field, line);
                        }
                    }
                    info.fields.push_back(field);
                    add_member(field, line);
                }
                struct_ids[name] = static_cast<std::uint16_t>(structs.size());
                info.field_types.assign(count, std::string());
                structs.push_back(std::move(info));
            } else if (w[0] == ".fieldtype") {
                if (w.size() != 4) {
                    throw asm_error(".fieldtype struct index descriptor", line);
                }
                std::string type = parse_string(w[1], line);
                auto type_it = struct_ids.find(type);
                if (type_it == struct_ids.end()) {
                    throw asm_error("field type on unknown struct: " + type,
                                    line);
                }
                std::uint32_t index = parse_u32(w[2], line);
                struct_info& info = structs[type_it->second];
                if (index >= info.fields.size()) {
                    throw asm_error(".fieldtype index is out of range", line);
                }
                std::string descriptor = parse_string(w[3], line);
                if (descriptor.empty()) {
                    throw asm_error(".fieldtype needs a descriptor", line);
                }
                if (info.field_types.size() < info.fields.size()) {
                    info.field_types.resize(info.fields.size());
                }
                info.field_types[index] = descriptor;
            } else if (w[0] == ".member") {
                if (w.size() != 2) {
                    throw asm_error(".member takes one name", line);
                }
                add_member(parse_string(w[1], line), line);
            } else if (w[0] == ".method") {
                if (w.size() != 4) {
                    throw asm_error(".method struct name function", line);
                }
                std::string type = parse_string(w[1], line);
                std::string name = parse_string(w[2], line);
                auto type_it = struct_ids.find(type);
                if (type_it == struct_ids.end()) {
                    throw asm_error("method on unknown struct: " + type, line);
                }
                if (w[3].size() < 1) {
                    throw asm_error(".method needs a function name", line);
                }
                pending_methods.push_back(
                    pending_method{type_it->second, name, w[3]});
                add_member(name, line);
            } else if (w[0] == ".function") {
                if (w.size() != 4 && w.size() != 5) {
                    throw asm_error(".function name arity locals [min_arity]",
                                    line);
                }
                if (current >= 0) {
                    functions[static_cast<std::size_t>(current)].end = code_size;
                }
                std::string name = w[1];
                if (defined_here.count(name) != 0) {
                    throw asm_error("duplicate function: " + name, line);
                }
                defined_here[name] = true;
                std::uint16_t arity = parse_u16(w[2], line);
                std::uint16_t locals = parse_u16(w[3], line);
                std::uint16_t min_arity =
                    w.size() == 5 ? parse_u16(w[4], line) : arity;
                if (min_arity > arity) {
                    throw asm_error("min_arity cannot exceed arity", line);
                }
                std::uint32_t slots = static_cast<std::uint32_t>(arity) + locals;
                if (slots > std::numeric_limits<std::uint16_t>::max()) {
                    throw asm_error("too many locals", line);
                }
                function_info f;
                f.name = name;
                f.arity = arity;
                f.min_arity = min_arity;
                f.locals = locals;
                f.slots = static_cast<std::uint16_t>(slots);
                f.entry = code_size;
                f.end = code_size;

                auto existing = funcs.find(name);
                if (existing != funcs.end()) {
                    // the old index survives, otherwise every call already
                    // encoded in the target keeps calling the old body
                    labels[name] = code_size;
                    functions[existing->second] = f;
                    current = existing->second;
                } else {
                    // a function name also becomes a label, so the two tables
                    // have to stay disjoint
                    if (declared_labels.count(name) != 0) {
                        throw asm_error("function clashes with label: " + name,
                                        line);
                    }
                    labels[name] = code_size;
                    funcs[name] = static_cast<std::uint16_t>(functions.size());
                    functions.push_back(f);
                    current = static_cast<std::int32_t>(functions.size() - 1);
                }
            } else if (w[0] == ".end") {
                if (w.size() != 1) {
                    throw asm_error(".end takes no operands", line);
                }
                if (current < 0) {
                    throw asm_error(".end without .function", line);
                }
                functions[static_cast<std::size_t>(current)].end = code_size;
                current = -1;
            } else {
                throw asm_error("unknown directive: " + w[0], line);
            }
            continue;
        }

        // a bare label records the current offset and emits no bytes at all
        if (text.back() == ':') {
            std::string name = trim(text.substr(0, text.size() - 1));
            if (name.empty()) {
                throw asm_error("empty label", line);
            }
            if (labels.count(name) != 0) {
                throw asm_error("duplicate label: " + name, line);
            }
            declared_labels[name] = true;
            labels[name] = code_size;
            continue;
        }

        if (current < 0) {
            throw asm_error("instruction outside a function", line);
        }
        instruction_text in = parse_instruction(text, line);
        std::uint32_t n = encoded_size(in, line);
        constexpr std::uint32_t max_code_size = 32u * 1024u * 1024u;
        if (n > max_code_size || code_size > max_code_size - n) {
            throw asm_error("program is too large", line);
        }
        items.push_back(item{code_size, line, source_line, source_file, text});
        code_size += n;
    }

    if (current >= 0) {
        functions[static_cast<std::size_t>(current)].end = code_size;
    }
    if (functions.empty()) {
        throw asm_error("program has no functions", 0);
    }
    if (functions.front().arity != 0) {
        throw asm_error("entry function must take no arguments", 0);
    }

    // field_index is indexed by member id, so a field lookup is one array read
    // instead of a string comparison. a patch can add members, so every struct
    // grows an index row; seeded structs keep their method bindings while the
    // ones declared here start empty
    for (auto& info : structs) {
        info.field_index.resize(members.size(),
                                std::numeric_limits<std::uint16_t>::max());
        info.method_index.resize(members.size(),
                                 std::numeric_limits<std::uint16_t>::max());
        for (std::size_t i = 0; i < info.fields.size(); ++i) {
            info.field_index[member_ids.at(info.fields[i])] =
                static_cast<std::uint16_t>(i);
        }
    }
    // methods wait here until every function is known, because .method is
    // allowed to appear before the body it names
    for (const auto& m : pending_methods) {
        auto fn = funcs.find(m.fn);
        if (fn == funcs.end()) {
            throw asm_error("method body not found: " + m.fn, 0);
        }
        auto& info = structs[m.type];
        std::uint16_t mid = member_ids.at(m.name);
        if (info.method_index[mid] != std::numeric_limits<std::uint16_t>::max()) {
            throw asm_error("duplicate method: " + m.name, 0);
        }
        info.method_index[mid] = fn->second;
    }

    program p;
    p.name = program_name;
    p.global_count = global_count;
    p.functions = std::move(functions);
    p.structs = std::move(structs);
    p.members = std::move(members);
    p.files = std::move(files);
    p.native_names = seed != nullptr ? seed->native_names
                                     : std::vector<std::string>{};
    p.code.resize(code_size);
    if (seed != nullptr) {
        // the old body becomes unreachable but stays in place; offsets in the
        // target keep their meaning, and the verifier is happy to walk dead
        // instructions it can decode
        std::copy(seed->code.begin(), seed->code.end(), p.code.begin());
        p.lines = seed->lines;
    }

    // keep only the offsets where the source location actually changes
    std::uint32_t last_line = p.lines.empty() ? 0 : p.lines.back().line;
    std::uint32_t last_file = p.lines.empty() ? 0 : p.lines.back().file;
    for (const auto& it : items) {
        if (it.src_line == 0 ||
            (it.src_line == last_line && it.src_file == last_file)) {
            continue;
        }
        p.lines.push_back(line_info{it.offset,
                                    static_cast<std::uint32_t>(it.src_line),
                                    it.src_file});
        last_line = static_cast<std::uint32_t>(it.src_line);
        last_file = it.src_file;
    }

    for (const auto& it : items) {
        // offsets and labels are already settled; this pass just writes the bytes
        instruction_text in = parse_instruction(it.text, it.line);
        if (in.code == op::call_native) {
            const int id = native_id(in.str);
            if (id >= 0) {
                const std::size_t slot = static_cast<std::size_t>(id);
                if (p.native_names.size() <= slot) {
                    p.native_names.resize(slot + 1);
                }
                p.native_names[slot] = in.str;
            }
        }
        encode_instruction(p.code, it.offset, in, labels, funcs, struct_ids,
                           p.structs, member_ids, it.line);
    }
    return p;
}

program assemble(const std::string& source, const std::string& source_name) {
    return assemble_impl(source, source_name, nullptr);
}

program assemble_patch(const std::string& source, const program& target,
                       const std::string& source_name) {
    return assemble_impl(source, source_name, &target);
}

}
