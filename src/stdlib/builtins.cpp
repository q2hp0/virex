#include "stdlib/builtins.h"
#include "bytecode/program.h"
#include "common/error.h"
#include "common/value.h"
#include <cctype>
#include <cmath>
#include <cstring>
#include <limits>
#include <ostream>
#include <string_view>

namespace virex {

namespace {

object_header* want_string(const heap& h, value v, std::size_t pc, const char* what) {
    object_header* o = h.object_of(v);
    if (o == nullptr || o->kind != obj_kind::string) {
        throw vm_error(std::string(what) + " expects strings", pc);
    }
    return o;
}

value string_copy(heap& h, const std::string& s) {
    return make_obj(h.alloc_string(s.data(), s.size()));
}

// module mangled names look like m12__Point; users should only see the local
// part in diagnostics and record formatting.
std::string display_name(const std::string& name) {
    if (name.size() > 3 && name[0] == 'm') {
        std::size_t at = name.find("__");
        if (at != std::string::npos && at > 1) {
            bool digits = true;
            for (std::size_t i = 1; i < at; ++i) {
                if (!std::isdigit(static_cast<unsigned char>(name[i]))) {
                    digits = false;
                    break;
                }
            }
            if (digits) {
                return name.substr(at + 2);
            }
        }
    }
    return name;
}

}

value builtin_to_string(value v, heap& h, std::size_t pc) {
    if (is_int(v)) {
        return make_obj(h.alloc_string(std::to_string(int_of(v)).data(), std::to_string(int_of(v)).size()));
    }
    if (is_null(v)) {
        return make_obj(h.alloc_string("null", 4));
    }
    object_header* o = h.object_of(v);
    if (o == nullptr) {
        throw vm_error("to_string expects a value", pc);
    }
    if (o->kind == obj_kind::real) {
        std::string text = format_real(*real_data(o));
        return make_obj(h.alloc_string(text.data(), text.size()));
    }
    if (o->kind != obj_kind::string) {
        throw vm_error("to_string expects a value", pc);
    }
    return v;
}

value builtin_to_int(value v, const heap& h, std::size_t pc) {
    if (is_int(v)) {
        return v;
    }
    if (is_null(v)) {
        return make_int(0);
    }
    object_header* o = h.object_of(v);
    if (o != nullptr && o->kind == obj_kind::real) {
        double d = *real_data(o);
        if (!std::isfinite(d)) {
            throw vm_error("int cannot convert a non finite real", pc);
        }
        double t = std::trunc(d);
        const double min_real = -4611686018427387904.0;
        const double limit = 4611686018427387904.0;
        if (t < min_real || t >= limit) {
            throw vm_error("real is out of int range", pc);
        }
        return make_int(static_cast<std::int64_t>(t));
    }
    if (o == nullptr || o->kind != obj_kind::string) {
        throw vm_error("int expects an int or string", pc);
    }
    const char* data = string_data(o);
    std::size_t len = o->length;
    std::size_t i = 0;
    bool negative = false;
    if (i < len && (data[i] == '+' || data[i] == '-')) {
        negative = data[i] == '-';
        ++i;
    }
    if (i == len) {
        throw vm_error("int cannot parse an empty string", pc);
    }
    const std::uint64_t limit = negative
        ? (static_cast<std::uint64_t>(1) << 62)
        : ((static_cast<std::uint64_t>(1) << 62) - 1);
    std::uint64_t mag = 0;
    for (; i < len; ++i) {
        unsigned char c = static_cast<unsigned char>(data[i]);
        if (c < '0' || c > '9') {
            throw vm_error("int cannot parse the string", pc);
        }
        std::uint64_t digit = static_cast<std::uint64_t>(c - '0');
        if (mag > (limit - digit) / 10) {
            throw vm_error("int literal out of range", pc);
        }
        mag = mag * 10 + digit;
    }
    std::int64_t n = negative ? -static_cast<std::int64_t>(mag)
                              : static_cast<std::int64_t>(mag);
    return make_int(n);
}

value builtin_len(value v, const heap& h, std::size_t pc) {
    object_header* o = h.object_of(v);
    if (o == nullptr) {
        throw vm_error("len expects a string, list or map", pc);
    }
    if (o->kind == obj_kind::map) {
        return make_int(static_cast<std::int64_t>(o->length / 2));
    }
    if (o->kind != obj_kind::string && o->kind != obj_kind::list) {
        throw vm_error("len expects a string, list or map", pc);
    }
    return make_int(static_cast<std::int64_t>(o->length));
}

value builtin_load_index(value container, value index, const heap& h, std::size_t pc) {
    object_header* o = h.object_of(container);
    if (o == nullptr) {
        throw vm_error("index on a non object", pc);
    }
    if (o->kind == obj_kind::map) {
        value out = null_value;
        if (!h.map_get(o, index, out)) {
            return null_value;
        }
        return out;
    }
    if (!is_int(index)) {
        throw vm_error("index must be an int", pc);
    }
    std::int64_t i = int_of(index);
    if (i < 0 || static_cast<std::uint64_t>(i) >= o->length) {
        throw vm_error("index out of range", pc);
    }
    if (o->kind == obj_kind::string) {
        return make_int(static_cast<std::int64_t>(
            static_cast<unsigned char>(string_data(o)[i])));
    }
    if (o->kind == obj_kind::list) {
        return list_data(o)[i];
    }
    throw vm_error("index on an unknown object", pc);
}

void builtin_store_index(value container, value index, value item,
                         heap& h, std::size_t pc) {
    object_header* o = h.object_of(container);
    if (o == nullptr) {
        throw vm_error("store_index expects a list or map", pc);
    }
    if (o->kind == obj_kind::map) {
        h.map_set(o, index, item);
        return;
    }
    if (!is_int(index)) {
        throw vm_error("index must be an int", pc);
    }
    std::int64_t i = int_of(index);
    if (o->kind != obj_kind::list) {
        throw vm_error("store_index expects a list or map", pc);
    }
    if (i < 0 || static_cast<std::uint64_t>(i) >= o->length) {
        throw vm_error("index out of range", pc);
    }
    list_data(o)[i] = item;
}

value builtin_add(value a, value b, heap& h, std::size_t pc) {
    if (is_int(a) && is_int(b)) {
        return a + b;
    }
    if (is_obj(a) && is_obj(b)) {
        object_header* oa = h.object_of(a);
        object_header* ob = h.object_of(b);
        if (oa != nullptr && ob != nullptr &&
            oa->kind == obj_kind::string && ob->kind == obj_kind::string) {
            std::size_t total = static_cast<std::size_t>(oa->length) + ob->length;
            if (total > std::numeric_limits<std::uint32_t>::max()) {
                throw vm_error("string is too long", pc);
            }
            object_header* out = h.alloc_string(nullptr, total);
            char* dst = string_data(out);
            std::memcpy(dst, string_data(oa), oa->length);
            std::memcpy(dst + oa->length, string_data(ob), ob->length);
            dst[total] = '\0';
            return make_obj(out);
        }
    }
    if (is_number_value(a, h) && is_number_value(b, h)) {
        return numeric_add(a, b, h, pc);
    }
    throw vm_error("add expects two ints, two reals or two strings", pc);
}

value builtin_str_concat(value a, value b, heap& h, std::size_t pc) {
    object_header* oa = h.object_of(a);
    object_header* ob = h.object_of(b);
    if (oa == nullptr || oa->kind != obj_kind::string ||
        ob == nullptr || ob->kind != obj_kind::string) {
        throw vm_error("concat expects strings", pc);
    }
    std::size_t total = static_cast<std::size_t>(oa->length) + ob->length;
    if (total > std::numeric_limits<std::uint32_t>::max()) {
        throw vm_error("string is too long", pc);
    }
    object_header* out = h.alloc_string(nullptr, total);
    char* dst = string_data(out);
    std::memcpy(dst, string_data(oa), oa->length);
    std::memcpy(dst + oa->length, string_data(ob), ob->length);
    dst[total] = '\0';
    return make_obj(out);
}

value builtin_slice(value source, value start, value end, heap& h,
                    std::size_t pc) {
    object_header* o = h.object_of(source);
    if (o == nullptr ||
        (o->kind != obj_kind::string && o->kind != obj_kind::list)) {
        throw vm_error("slice expects a string or list", pc);
    }
    if (!is_int(start) || !is_int(end)) {
        throw vm_error("slice bounds must be ints", pc);
    }
    std::int64_t a = int_of(start);
    std::int64_t b = int_of(end);
    if (a < 0 || b < a || static_cast<std::uint64_t>(b) > o->length) {
        throw vm_error("slice out of range", pc);
    }
    std::size_t n = static_cast<std::size_t>(b - a);
    if (o->kind == obj_kind::list) {
        object_header* out = h.alloc_list(n);
        value* dst = list_data(out);
        value* src = list_data(o);
        for (std::size_t i = 0; i < n; ++i) {
            dst[i] = src[a + i];
        }
        return make_obj(out);
    }
    object_header* out = h.alloc_string(string_data(o) + a, n);
    return make_obj(out);
}

value builtin_str_find(value s, value needle, const heap& h, std::size_t pc) {
    object_header* os = h.object_of(s);
    object_header* on = h.object_of(needle);
    if (os == nullptr || os->kind != obj_kind::string ||
        on == nullptr || on->kind != obj_kind::string) {
        throw vm_error("find expects strings", pc);
    }
    std::string_view hay(string_data(os), os->length);
    std::string_view sub(string_data(on), on->length);
    std::size_t at = hay.find(sub);
    if (at == std::string_view::npos) {
        return make_int(-1);
    }
    return make_int(static_cast<std::int64_t>(at));
}

value builtin_str_upper(value s, heap& h, std::size_t pc) {
    object_header* o = want_string(h, s, pc, "upper");
    std::string out(string_data(o), o->length);
    for (char& c : out) {
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
    return string_copy(h, out);
}

value builtin_str_lower(value s, heap& h, std::size_t pc) {
    object_header* o = want_string(h, s, pc, "lower");
    std::string out(string_data(o), o->length);
    for (char& c : out) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return string_copy(h, out);
}

value builtin_str_trim(value s, heap& h, std::size_t pc) {
    object_header* o = want_string(h, s, pc, "trim");
    const char* data = string_data(o);
    std::size_t begin = 0;
    std::size_t end = o->length;
    while (begin < end && std::isspace(static_cast<unsigned char>(data[begin]))) {
        ++begin;
    }
    while (end > begin && std::isspace(static_cast<unsigned char>(data[end - 1]))) {
        --end;
    }
    return string_copy(h, std::string(data + begin, end - begin));
}

value builtin_str_starts(value s, value prefix, const heap& h, std::size_t pc) {
    object_header* os = want_string(h, s, pc, "starts");
    object_header* op = want_string(h, prefix, pc, "starts");
    if (op->length > os->length) {
        return make_bool(false);
    }
    return make_bool(std::memcmp(string_data(os), string_data(op), op->length) == 0);
}

value builtin_str_ends(value s, value suffix, const heap& h, std::size_t pc) {
    object_header* os = want_string(h, s, pc, "ends");
    object_header* op = want_string(h, suffix, pc, "ends");
    if (op->length > os->length) {
        return make_bool(false);
    }
    std::size_t at = static_cast<std::size_t>(os->length) - op->length;
    return make_bool(std::memcmp(string_data(os) + at, string_data(op), op->length) == 0);
}

value builtin_str_contains(value s, value needle, const heap& h, std::size_t pc) {
    object_header* os = want_string(h, s, pc, "contains");
    object_header* on = want_string(h, needle, pc, "contains");
    std::string_view hay(string_data(os), os->length);
    std::string_view sub(string_data(on), on->length);
    return make_bool(hay.find(sub) != std::string_view::npos);
}

value builtin_str_replace(value s, value needle, value with,
                          heap& h, std::size_t pc) {
    object_header* os = want_string(h, s, pc, "replace");
    object_header* on = want_string(h, needle, pc, "replace");
    object_header* ow = want_string(h, with, pc, "replace");
    std::string_view source(string_data(os), os->length);
    std::string_view from(string_data(on), on->length);
    std::string_view to(string_data(ow), ow->length);
    if (from.empty()) {
        return string_copy(h, std::string(source));
    }
    std::string out;
    std::size_t at = 0;
    while (at < source.size()) {
        std::size_t hit = source.find(from, at);
        if (hit == std::string_view::npos) {
            out.append(source.data() + at, source.size() - at);
            break;
        }
        out.append(source.data() + at, hit - at);
        out.append(to.data(), to.size());
        at = hit + from.size();
        if (out.size() > std::numeric_limits<std::uint32_t>::max()) {
            throw vm_error("string is too long", pc);
        }
    }
    return string_copy(h, out);
}

value builtin_str_repeat(value s, value count, heap& h, std::size_t pc) {
    object_header* os = want_string(h, s, pc, "repeat");
    if (!is_int(count)) {
        throw vm_error("repeat count must be an int", pc);
    }
    std::int64_t n = int_of(count);
    if (n < 0) {
        throw vm_error("repeat count must not be negative", pc);
    }
    std::size_t total = static_cast<std::size_t>(os->length) *
                        static_cast<std::size_t>(n);
    if (n != 0 && total / static_cast<std::size_t>(n) != os->length) {
        throw vm_error("string is too long", pc);
    }
    if (total > std::numeric_limits<std::uint32_t>::max()) {
        throw vm_error("string is too long", pc);
    }
    std::string out;
    out.reserve(total);
    for (std::int64_t i = 0; i < n; ++i) {
        out.append(string_data(os), os->length);
    }
    return string_copy(h, out);
}

value builtin_chr(value v, heap& h, std::size_t pc) {
    if (!is_int(v)) {
        throw vm_error("chr expects an int", pc);
    }
    std::int64_t n = int_of(v);
    if (n < 0 || n > 255) {
        throw vm_error("chr expects a byte value", pc);
    }
    char c = static_cast<char>(n);
    return make_obj(h.alloc_string(&c, 1));
}

value builtin_ord(value v, const heap& h, std::size_t pc) {
    object_header* o = want_string(h, v, pc, "ord");
    if (o->length == 0) {
        throw vm_error("ord expects a non empty string", pc);
    }
    return make_int(static_cast<std::int64_t>(
        static_cast<unsigned char>(string_data(o)[0])));
}

bool value_equal(value a, value b, const heap& h) {
    if (is_number_value(a, h) && is_number_value(b, h)) {
        return numeric_equal(a, b, h);
    }
    if (a == b) {
        return true;
    }
    if (!is_obj(a) || !is_obj(b)) {
        return false;
    }
    object_header* oa = h.object_of(a);
    object_header* ob = h.object_of(b);
    if (oa == nullptr || ob == nullptr) {
        return false;
    }
    if (oa->kind != obj_kind::string || ob->kind != obj_kind::string) {
        return false;
    }
    if (oa->length != ob->length) {
        return false;
    }
    return std::memcmp(string_data(oa), string_data(ob), oa->length) == 0;
}

value builtin_contains(value container, value needle, const heap& h,
                       std::size_t pc) {
    object_header* o = h.object_of(container);
    if (o == nullptr) {
        throw vm_error("in expects a list, string, or map", pc);
    }
    if (o->kind == obj_kind::list) {
        for (std::uint32_t i = 0; i < o->length; ++i) {
            if (value_equal(list_data(o)[i], needle, h)) {
                return make_bool(true);
            }
        }
        return make_bool(false);
    }
    if (o->kind == obj_kind::map) {
        return builtin_map_has(container, needle, h, pc);
    }
    if (o->kind == obj_kind::string) {
        if (is_int(needle)) {
            std::int64_t byte = int_of(needle);
            if (byte < 0 || byte > 255) {
                return make_bool(false);
            }
            for (std::uint32_t i = 0; i < o->length; ++i) {
                if (static_cast<unsigned char>(string_data(o)[i]) ==
                    static_cast<unsigned char>(byte)) {
                    return make_bool(true);
                }
            }
            return make_bool(false);
        }
        return builtin_str_contains(container, needle, h, pc);
    }
    throw vm_error("in expects a list, string, or map", pc);
}

int value_compare(value a, value b, const heap& h, std::size_t pc) {
    if (is_number_value(a, h) && is_number_value(b, h)) {
        number_order o = numeric_compare(a, b, h, pc);
        if (o == number_order::unordered) {
            return 0;
        }
        return o == number_order::less ? -1 : (o == number_order::greater ? 1 : 0);
    }
    if (is_obj(a) && is_obj(b)) {
        object_header* oa = h.object_of(a);
        object_header* ob = h.object_of(b);
        if (oa != nullptr && ob != nullptr &&
            oa->kind == obj_kind::string && ob->kind == obj_kind::string) {
            std::size_t n = oa->length < ob->length ? oa->length : ob->length;
            int c = std::memcmp(string_data(oa), string_data(ob), n);
            if (c != 0) {
                return c < 0 ? -1 : 1;
            }
            return oa->length < ob->length ? -1 : (oa->length > ob->length ? 1 : 0);
        }
    }
    throw vm_error("compare expects two numbers or two strings", pc);
}

std::string format_value(value v, const heap& h, std::size_t pc, int depth) {
    if (is_int(v)) {
        return std::to_string(int_of(v));
    }
    if (is_null(v)) {
        return "null";
    }
    if (depth > 8) {
        return "...";
    }
    object_header* o = h.object_of(v);
    if (o == nullptr) {
        return "<bad ref>";
    }
    if (o->kind == obj_kind::real) {
        return format_real(*real_data(o));
    }
    if (o->kind == obj_kind::string) {
        std::string s = std::string(string_data(o), o->length);
        std::string result;
        for (char c : s) {
            if (c == '\\') {
                result += "\\\\";
            } else if (c == '"') {
                result += "\\\"";
            } else if (c == '\n') {
                result += "\\n";
            } else if (c == '\r') {
                result += "\\r";
            } else if (c == '\t') {
                result += "\\t";
            } else {
                result += c;
            }
        }
        return "\"" + result + "\"";
    }
    if (o->kind == obj_kind::list) {
        // Format list as [item1, item2, ...]
        std::string result = "[";
        const value* items = list_data(o);
        std::size_t n = static_cast<std::size_t>(o->length);
        for (std::size_t i = 0; i < n; ++i) {
            if (i > 0) {
                result += ", ";
            }
            result += format_value(items[i], h, pc, depth + 1);
        }
        result += "]";
        return result;
    }
    if (o->kind == obj_kind::map) {
        // format map as {key: value, key: value, ...}
        std::string result = "{";
        const value* items = map_data(o);
        std::uint32_t pairs = o->length / 2;
        for (std::uint32_t i = 0; i < pairs; ++i) {
            if (i > 0) {
                result += ", ";
            }
            result += format_value(items[2 * i], h, pc, depth + 1);
            result += ": ";
            result += format_value(items[2 * i + 1], h, pc, depth + 1);
        }
        result += "}";
        return result;
    }
    if (o->kind == obj_kind::closure) {
        const program* p = h.type_program();
        std::string name = "function";
        if (p != nullptr && o->type_id < p->functions.size()) {
            name = display_name(p->functions[o->type_id].name);
            if (name.rfind("__vx_thunk_", 0) == 0) {
                name = name.substr(11);
            }
            if (name.rfind("builtin_", 0) == 0) {
                name = name.substr(8);
            } else if (name.rfind("native_", 0) == 0) {
                name = name.substr(7);
            }
            if (name.find("vx_lambda_") != std::string::npos) {
                name = "lambda";
            }
        }
        return "<fn " + name + ">";
    }
    if (o->kind == obj_kind::record) {
        const program* p = h.type_program();
        std::string type_name = "record";
        const struct_info* info = nullptr;
        if (p != nullptr && o->type_id < p->structs.size()) {
            info = &p->structs[o->type_id];
            type_name = display_name(info->name);
        }
        std::string result = type_name + "{";
        for (std::uint32_t i = 0; i < o->length; ++i) {
            if (i > 0) {
                result += ", ";
            }
            if (info != nullptr && i < info->fields.size()) {
                result += info->fields[i];
            } else {
                result += std::to_string(i);
            }
            result += ": ";
            result += format_value(record_data(o)[i], h, pc, depth + 1);
        }
        result += "}";
        return result;
    }
    if (o->kind == obj_kind::cell) {
        // cells are an implementation detail; show the value inside so a raw
        // one that somehow reaches print still reads sensibly
        return format_value(cell_data(o)[0], h, pc, depth + 1);
    }
    throw vm_error("unknown object kind", pc);
}

void builtin_print(std::ostream& out, value v, const heap& h, std::size_t pc) {
    object_header* obj = h.object_of(v);
    if (obj != nullptr && obj->kind == obj_kind::string) {
        out.write(string_data(obj), obj->length);
    } else {
        out << format_value(v, h, pc, 0);
    }
    out << "\n";
}

} // namespace virex
