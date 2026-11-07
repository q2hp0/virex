#include "stdlib/builtins.h"
#include "common/error.h"
#include "common/value.h"
#include <cstring>
#include <limits>
#include <ostream>

namespace virex {

value builtin_to_string(value v, heap& h, std::size_t pc) {
    if (is_int(v)) {
        return make_obj(h.alloc_string(std::to_string(int_of(v)).data(), std::to_string(int_of(v)).size()));
    }
    if (is_null(v)) {
        return make_obj(h.alloc_string("null", 4));
    }
    object_header* o = h.object_of(v);
    if (o == nullptr || o->kind != obj_kind::string) {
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
    return make_int(static_cast<std::int64_t>(o->length));
}

value builtin_load_index(value container, value index, const heap& h, std::size_t pc) {
    if (!is_int(index)) {
        throw vm_error("index must be an int", pc);
    }
    std::int64_t i = int_of(index);
    object_header* o = h.object_of(container);
    if (o == nullptr) {
        throw vm_error("index on a non object", pc);
    }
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
    if (!is_int(index)) {
        throw vm_error("index must be an int", pc);
    }
    std::int64_t i = int_of(index);
    object_header* o = h.object_of(container);
    if (o == nullptr || o->kind != obj_kind::list) {
        throw vm_error("store_index expects a list", pc);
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
    throw vm_error("add expects two ints or two strings", pc);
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

value builtin_str_slice(value s, value start, value end, heap& h, std::size_t pc) {
    object_header* os = h.object_of(s);
    if (os == nullptr || os->kind != obj_kind::string) {
        throw vm_error("slice expects a string", pc);
    }
    if (!is_int(start) || !is_int(end)) {
        throw vm_error("slice bounds must be ints", pc);
    }
    std::int64_t a = int_of(start);
    std::int64_t b = int_of(end);
    if (a < 0 || b < a || static_cast<std::uint64_t>(b) > os->length) {
        throw vm_error("slice out of range", pc);
    }
    std::size_t n = static_cast<std::size_t>(b - a);
    object_header* out = h.alloc_string(string_data(os) + a, n);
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

void builtin_list_push(value list, value v, heap& h, std::size_t pc) {
    object_header* o = h.object_of(list);
    if (o == nullptr || o->kind != obj_kind::list) {
        throw vm_error("push expects a list", pc);
    }
    h.list_push(o, v);
}

value builtin_list_pop(value list, heap& h, std::size_t pc) {
    object_header* o = h.object_of(list);
    if (o == nullptr || o->kind != obj_kind::list) {
        throw vm_error("pop expects a list", pc);
    }
    if (o->length == 0) {
        throw vm_error("pop from an empty list", pc);
    }
    return h.list_pop(o);
}

void builtin_list_insert(value list, value index, value v, heap& h, std::size_t pc) {
    object_header* o = h.object_of(list);
    if (o == nullptr || o->kind != obj_kind::list) {
        throw vm_error("insert expects a list", pc);
    }
    if (!is_int(index)) {
        throw vm_error("insert index must be an int", pc);
    }
    std::int64_t i = int_of(index);
    if (i < 0 || static_cast<std::uint64_t>(i) > o->length) {
        throw vm_error("insert index out of range", pc);
    }
    h.list_insert(o, static_cast<std::size_t>(i), v);
}

value builtin_list_remove(value list, value index, heap& h, std::size_t pc) {
    object_header* o = h.object_of(list);
    if (o == nullptr || o->kind != obj_kind::list) {
        throw vm_error("remove expects a list", pc);
    }
    if (!is_int(index)) {
        throw vm_error("remove index must be an int", pc);
    }
    std::int64_t i = int_of(index);
    if (i < 0 || static_cast<std::uint64_t>(i) >= o->length) {
        throw vm_error("remove index out of range", pc);
    }
    return h.list_remove(o, static_cast<std::size_t>(i));
}

value builtin_map_get(value map, value key, const heap& h, std::size_t pc) {
    object_header* o = h.object_of(map);
    if (o == nullptr || o->kind != obj_kind::map) {
        throw vm_error("get expects a map", pc);
    }
    value out = null_value;
    if (!h.map_get(o, key, out)) {
        throw vm_error("key not found in map", pc);
    }
    return out;
}

value builtin_map_set(value map, value key, value v, heap& h, std::size_t pc) {
    object_header* o = h.object_of(map);
    if (o == nullptr || o->kind != obj_kind::map) {
        throw vm_error("set expects a map", pc);
    }
    h.map_set(o, key, v);
    return map;
}

value builtin_map_has(value map, value key, const heap& h, std::size_t pc) {
    object_header* o = h.object_of(map);
    if (o == nullptr || o->kind != obj_kind::map) {
        throw vm_error("has expects a map", pc);
    }
    return make_bool(h.map_has(o, key));
}

value builtin_map_delete(value map, value key, heap& h, std::size_t pc) {
    object_header* o = h.object_of(map);
    if (o == nullptr || o->kind != obj_kind::map) {
        throw vm_error("del expects a map", pc);
    }
    return make_bool(h.map_delete(o, key));
}

value builtin_map_len(value map, const heap& h, std::size_t pc) {
    object_header* o = h.object_of(map);
    if (o == nullptr || o->kind != obj_kind::map) {
        throw vm_error("maplen expects a map", pc);
    }
    return make_int(static_cast<std::int64_t>(h.map_len(o)));
}

bool value_equal(value a, value b, const heap& h) {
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

int value_compare(value a, value b, const heap& h, std::size_t pc) {
    if (is_int(a) && is_int(b)) {
        std::int64_t x = int_of(a);
        std::int64_t y = int_of(b);
        return x < y ? -1 : (x > y ? 1 : 0);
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
    throw vm_error("compare expects two ints or two strings", pc);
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
    if (o->kind == obj_kind::string) {
        // Escape special characters: backslash and double quote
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
