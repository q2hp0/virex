#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace gocpp {

struct GoExpvarInt {
    std::int64_t v = 0;
};

struct GoExpvarFloat {
    double v = 0.0;
};

struct GoExpvarString {
    std::string v;
};

struct GoExpvarMap;

struct GoExpvarVar {
    enum Kind { KindNil, KindInt, KindFloat, KindString, KindMap } kind = KindNil;
    std::shared_ptr<void> ptr;

    GoExpvarVar() = default;
    GoExpvarVar(std::nullptr_t) : kind(KindNil), ptr(nullptr) {}

    bool is_nil() const { return kind == KindNil || ptr == nullptr; }
};

inline bool expvar_var_is_nil(const GoExpvarVar& v) { return v.is_nil(); }

// forward decls
inline std::string expvar_int_string(GoExpvarInt* v);
inline std::string expvar_float_string(GoExpvarFloat* v);
inline std::string expvar_string_string(GoExpvarString* v);
inline std::string expvar_map_string(GoExpvarMap* v);
inline std::string expvar_json_quote(const std::string& s);

inline GoExpvarVar expvar_var_from_int(GoExpvarInt* p) {
    GoExpvarVar v;
    v.ptr = std::shared_ptr<GoExpvarInt>(std::shared_ptr<void>(), p);
    v.kind = GoExpvarVar::KindInt;
    return v;
}
inline GoExpvarVar expvar_var_from_float(GoExpvarFloat* p) {
    GoExpvarVar v;
    v.ptr = std::shared_ptr<GoExpvarFloat>(std::shared_ptr<void>(), p);
    v.kind = GoExpvarVar::KindFloat;
    return v;
}
inline GoExpvarVar expvar_var_from_string(GoExpvarString* p) {
    GoExpvarVar v;
    v.ptr = std::shared_ptr<GoExpvarString>(std::shared_ptr<void>(), p);
    v.kind = GoExpvarVar::KindString;
    return v;
}
inline GoExpvarVar expvar_var_from_map(GoExpvarMap* p);

inline std::string expvar_var_string(const GoExpvarVar& v) {
    if (v.is_nil()) return "null";
    switch (v.kind) {
        case GoExpvarVar::KindInt:
            return expvar_int_string(static_cast<GoExpvarInt*>(v.ptr.get()));
        case GoExpvarVar::KindFloat:
            return expvar_float_string(static_cast<GoExpvarFloat*>(v.ptr.get()));
        case GoExpvarVar::KindString:
            return expvar_string_string(static_cast<GoExpvarString*>(v.ptr.get()));
        case GoExpvarVar::KindMap:
            return expvar_map_string(static_cast<GoExpvarMap*>(v.ptr.get()));
        default:
            return "null";
    }
}

// Int
inline GoExpvarInt* expvar_int_alloc() { return new GoExpvarInt(); }
inline void expvar_int_add(GoExpvarInt* v, std::int64_t delta) { if (v) v->v += delta; }
inline void expvar_int_set(GoExpvarInt* v, std::int64_t value) { if (v) v->v = value; }
inline std::int64_t expvar_int_value(GoExpvarInt* v) { return v ? v->v : 0; }
inline std::string expvar_int_string(GoExpvarInt* v) {
    return std::to_string(expvar_int_value(v));
}

// Float
inline GoExpvarFloat* expvar_float_alloc() { return new GoExpvarFloat(); }
inline void expvar_float_add(GoExpvarFloat* v, double delta) { if (v) v->v += delta; }
inline void expvar_float_set(GoExpvarFloat* v, double value) { if (v) v->v = value; }
inline double expvar_float_value(GoExpvarFloat* v) { return v ? v->v : 0.0; }
inline std::string expvar_float_string(GoExpvarFloat* v) {
    return strconv_format_float(expvar_float_value(v), static_cast<std::int64_t>('g'), -1, 64);
}

// String
inline GoExpvarString* expvar_string_alloc() { return new GoExpvarString(); }
inline void expvar_string_set(GoExpvarString* v, const std::string& value) { if (v) v->v = value; }
inline std::string expvar_string_value(GoExpvarString* v) { return v ? v->v : std::string(); }
inline std::string expvar_string_string(GoExpvarString* v) {
    const std::string& s = v ? v->v : std::string();
    return expvar_json_quote(s);
}

// Map
struct GoExpvarMap {
    std::vector<std::pair<std::string, GoExpvarVar>> entries; // sorted by key
};

inline GoExpvarMap* expvar_map_alloc() { return new GoExpvarMap(); }
inline GoExpvarMap* expvar_map_init(GoExpvarMap* m) {
    if (m == nullptr) m = new GoExpvarMap();
    return m;
}

inline GoExpvarVar expvar_var_from_map(GoExpvarMap* p) {
    GoExpvarVar v;
    v.ptr = std::shared_ptr<GoExpvarMap>(std::shared_ptr<void>(), p);
    v.kind = GoExpvarVar::KindMap;
    return v;
}

// implicit conversions for convenience
inline GoExpvarVar expvar_as_var(GoExpvarInt* p) { return expvar_var_from_int(p); }
inline GoExpvarVar expvar_as_var(GoExpvarFloat* p) { return expvar_var_from_float(p); }
inline GoExpvarVar expvar_as_var(GoExpvarString* p) { return expvar_var_from_string(p); }
inline GoExpvarVar expvar_as_var(GoExpvarMap* p) { return expvar_var_from_map(p); }
inline GoExpvarVar expvar_as_var(const GoExpvarVar& v) { return v; }

inline int expvar_map_find(const GoExpvarMap* m, const std::string& key) {
    if (!m) return -1;
    int lo = 0, hi = static_cast<int>(m->entries.size());
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        if (m->entries[mid].first < key) lo = mid + 1;
        else hi = mid;
    }
    if (lo < static_cast<int>(m->entries.size()) && m->entries[lo].first == key) return lo;
    return -1;
}

inline GoExpvarVar expvar_map_get(GoExpvarMap* m, const std::string& key) {
    int idx = expvar_map_find(m, key);
    if (idx < 0) return GoExpvarVar{};
    return m->entries[idx].second;
}

inline void expvar_map_set(GoExpvarMap* m, const std::string& key, const GoExpvarVar& val) {
    if (!m) return;
    int idx = expvar_map_find(m, key);
    if (idx >= 0) { m->entries[idx].second = val; return; }
    auto it = std::lower_bound(m->entries.begin(), m->entries.end(), key,
        [](const auto& e, const std::string& k){ return e.first < k; });
    m->entries.insert(it, {key, val});
}
inline void expvar_map_set(GoExpvarMap* m, const std::string& key, GoExpvarInt* v) { expvar_map_set(m, key, expvar_var_from_int(v)); }
inline void expvar_map_set(GoExpvarMap* m, const std::string& key, GoExpvarFloat* v) { expvar_map_set(m, key, expvar_var_from_float(v)); }
inline void expvar_map_set(GoExpvarMap* m, const std::string& key, GoExpvarString* v) { expvar_map_set(m, key, expvar_var_from_string(v)); }
inline void expvar_map_set(GoExpvarMap* m, const std::string& key, GoExpvarMap* v) { expvar_map_set(m, key, expvar_var_from_map(v)); }

inline void expvar_map_add(GoExpvarMap* m, const std::string& key, std::int64_t delta) {
    if (!m) return;
    int idx = expvar_map_find(m, key);
    if (idx < 0) {
        GoExpvarInt* iv = expvar_int_alloc();
        iv->v = delta;
        expvar_map_set(m, key, expvar_var_from_int(iv));
        return;
    }
    if (m->entries[idx].second.kind == GoExpvarVar::KindInt) {
        expvar_int_add(static_cast<GoExpvarInt*>(m->entries[idx].second.ptr.get()), delta);
    }
}

inline void expvar_map_add_float(GoExpvarMap* m, const std::string& key, double delta) {
    if (!m) return;
    int idx = expvar_map_find(m, key);
    if (idx < 0) {
        GoExpvarFloat* fv = expvar_float_alloc();
        fv->v = delta;
        expvar_map_set(m, key, expvar_var_from_float(fv));
        return;
    }
    if (m->entries[idx].second.kind == GoExpvarVar::KindFloat) {
        expvar_float_add(static_cast<GoExpvarFloat*>(m->entries[idx].second.ptr.get()), delta);
    }
}

inline void expvar_map_delete(GoExpvarMap* m, const std::string& key) {
    if (!m) return;
    int idx = expvar_map_find(m, key);
    if (idx >= 0) {
        m->entries.erase(m->entries.begin() + idx);
    }
}

inline std::string expvar_json_quote(const std::string& s) {
    std::string out = "\"";
    const char hex[] = "0123456789abcdef";
    for (unsigned char c : s) {
        switch (c) {
            case '\\': out += "\\\\"; break;
            case '"': out += "\\\""; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    out += "\\u00";
                    out += hex[(c >> 4) & 0xF];
                    out += hex[c & 0xF];
                } else {
                    out += static_cast<char>(c);
                }
        }
    }
    out += "\"";
    return out;
}

inline std::string expvar_map_string(GoExpvarMap* m) {
    if (!m) return "{}";
    std::string out = "{";
    for (size_t i = 0; i < m->entries.size(); i++) {
        if (i) out += ", ";
        out += expvar_json_quote(m->entries[i].first);
        out += ": ";
        out += expvar_var_string(m->entries[i].second);
    }
    out += "}";
    return out;
}

// kept name for compatibility
inline std::string expvar_string_string_value_for_key(const std::string& s) {
    return expvar_json_quote(s);
}

// global registry
inline GoExpvarMap& expvar_global_map() {
    static GoExpvarMap* m = expvar_map_init(new GoExpvarMap());
    return *m;
}

inline void expvar_publish(const std::string& name, const GoExpvarVar& v) {
    expvar_map_set(&expvar_global_map(), name, v);
}
inline void expvar_publish(const std::string& name, GoExpvarInt* v) { expvar_publish(name, expvar_var_from_int(v)); }
inline void expvar_publish(const std::string& name, GoExpvarFloat* v) { expvar_publish(name, expvar_var_from_float(v)); }
inline void expvar_publish(const std::string& name, GoExpvarString* v) { expvar_publish(name, expvar_var_from_string(v)); }
inline void expvar_publish(const std::string& name, GoExpvarMap* v) { expvar_publish(name, expvar_var_from_map(v)); }

inline GoExpvarVar expvar_get(const std::string& name) {
    return expvar_map_get(&expvar_global_map(), name);
}

inline GoExpvarInt* expvar_new_int(const std::string& name) {
    GoExpvarInt* v = expvar_int_alloc();
    expvar_publish(name, expvar_var_from_int(v));
    return v;
}

inline GoExpvarFloat* expvar_new_float(const std::string& name) {
    GoExpvarFloat* v = expvar_float_alloc();
    expvar_publish(name, expvar_var_from_float(v));
    return v;
}

inline GoExpvarString* expvar_new_string(const std::string& name) {
    GoExpvarString* v = expvar_string_alloc();
    expvar_publish(name, expvar_var_from_string(v));
    return v;
}

inline GoExpvarMap* expvar_new_map(const std::string& name) {
    GoExpvarMap* v = expvar_map_init(expvar_map_alloc());
    expvar_publish(name, expvar_var_from_map(v));
    return v;
}

} // namespace gocpp

