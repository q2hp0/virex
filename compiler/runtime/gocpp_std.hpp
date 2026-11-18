// standard library bridge for c++ emitted by the go to c++ compiler.
//
// this header is included at the end of gocpp.hpp, after the core slice and
// printing layers exist. each helper maps one go package call to a small piece
// of the c++17 standard library, so generated code never has to name a c++
// container or algorithm directly. adding a helper here is the supported way
// to widen the go surface without changing emitted spelling.

#pragma once

#include <algorithm>
#include <array>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <dirent.h>
#include <fcntl.h>
#include <limits>
#include <memory>
#include <random>
#include <sstream>
#include <string>
#include <sys/stat.h>
#include <sys/types.h>
#include <thread>
#include <tuple>
#include <unistd.h>
#include <unordered_map>
#include <utility>
#include <vector>

namespace gocpp {

// keeps key and value types tied to the map, so an untyped go constant can
// convert to the stored type without breaking template argument deduction.
template <typename T>
struct type_identity { using type = T; };

// go maps wrap std::unordered_map. reads and writes stay separate so a lookup
// of a missing key returns the zero value without growing the map, matching go.
// the storage is shared because a go map is a reference type: copying a map
// variable, or passing it to a value receiver, must observe the same entries.
template <typename K, typename V>
struct Map {
    std::shared_ptr<std::unordered_map<K, V>> data;

    Map() = default;

    // a returned nil map is assigned to the named result, and a nil literal
    // has type std::nullptr_t in the emitted code. both spell the nil header.
    Map(std::nullptr_t) {}

    Map& operator=(std::nullptr_t) {
        data.reset();
        return *this;
    }

    Map(std::initializer_list<std::pair<K, V>> xs) {
        data = std::make_shared<std::unordered_map<K, V>>();
        for (const auto& item : xs) {
            data->insert(item);
        }
    }

    // a zero map is a nil map. writes through a copy of the map header reach
    // the same storage, which is what go code relies on.
    std::unordered_map<K, V>& ensure() {
        if (!data) {
            data = std::make_shared<std::unordered_map<K, V>>();
        }
        return *data;
    }

    std::int64_t size() const {
        return data ? static_cast<std::int64_t>(data->size()) : 0;
    }
};

template <typename K, typename V>
inline Map<K, V> map_lit(std::initializer_list<std::pair<K, V>> xs) {
    return Map<K, V>(xs);
}

// make(map[K]V) yields a usable, non-nil map in go. a plain Map{} is the nil
// zero value, so allocation has to be explicit here.
template <typename K, typename V>
inline Map<K, V> make_map() {
    Map<K, V> m;
    m.ensure();
    return m;
}

template <typename K, typename V>
inline std::int64_t map_len(const Map<K, V>& m) {
    return m.size();
}

template <typename K, typename V>
inline std::int64_t len(const Map<K, V>& m) {
    return map_len(m);
}

template <typename K, typename V>
inline bool map_has(const Map<K, V>& m,
                    const typename type_identity<K>::type& key) {
    if (!m.data) {
        return false;
    }
    return m.data->find(key) != m.data->end();
}

template <typename K, typename V>
inline V map_get(const Map<K, V>& m,
                 const typename type_identity<K>::type& key) {
    if (!m.data) {
        return V{};
    }
    const auto it = m.data->find(key);
    if (it == m.data->end()) {
        return V{};
    }
    return it->second;
}

// the two value form of a map read. go yields the zero value and false when the
// key is absent, which is what the comma-ok idiom depends on.
template <typename K, typename V>
inline std::tuple<V, bool> map_get_ok(
    const Map<K, V>& m, const typename type_identity<K>::type& key) {
    if (!m.data) {
        return std::make_tuple(V{}, false);
    }
    const auto it = m.data->find(key);
    if (it == m.data->end()) {
        return std::make_tuple(V{}, false);
    }
    return std::make_tuple(it->second, true);
}

// mirrors strconv.Atoi: leading sign, decimal digits, no surrounding space.
// the error text matches the go standard library, including the %q quoting of
// the offending input.
inline std::tuple<std::int64_t, Error> atoi(const std::string& s) {
    const auto invalid = [&s]() {
        return std::make_tuple(std::int64_t{0}, new_error(
            "strconv.Atoi: parsing " + quote_bytes(s) + ": invalid syntax"));
    };
    if (s.empty()) {
        return invalid();
    }
    std::size_t i = 0;
    bool neg = false;
    if (s[i] == '+' || s[i] == '-') {
        neg = s[i] == '-';
        i += 1;
        if (i == s.size()) {
            return invalid();
        }
    }
    std::uint64_t value = 0;
    const std::uint64_t limit = neg
        ? static_cast<std::uint64_t>(
              std::numeric_limits<std::int64_t>::max()) + 1u
        : static_cast<std::uint64_t>(
              std::numeric_limits<std::int64_t>::max());
    for (; i < s.size(); ++i) {
        const char c = s[i];
        if (c < '0' || c > '9') {
            return invalid();
        }
        const std::uint64_t digit = static_cast<std::uint64_t>(c - '0');
        if (value > (limit - digit) / 10u) {
            // go saturates on range errors rather than returning zero.
            const std::int64_t edge = neg
                ? std::numeric_limits<std::int64_t>::min()
                : std::numeric_limits<std::int64_t>::max();
            return std::make_tuple(edge, new_error(
                "strconv.Atoi: parsing " + quote_bytes(s)
                + ": value out of range"));
        }
        value = value * 10u + digit;
    }
    if (neg) {
        return std::make_tuple(static_cast<std::int64_t>(0u - value), Error());
    }
    return std::make_tuple(static_cast<std::int64_t>(value), Error());
}

template <typename K, typename V>
inline void map_set(Map<K, V>& m,
                    const typename type_identity<K>::type& key,
                    const typename type_identity<V>::type& value) {
    // writing through a nil map is a panic in go, not an implicit allocation.
    if (!m.data) {
        panic("assignment to entry in nil map");
    }
    (*m.data)[key] = value;
}

template <typename K, typename V>
inline void map_delete(Map<K, V>& m,
                       const typename type_identity<K>::type& key) {
    if (m.data) {
        m.data->erase(key);
    }
}

// go leaves map iteration order unspecified. the emitter walks this sorted
// snapshot so generated programs stay deterministic across runs.
template <typename K, typename V>
inline std::vector<K> map_sorted_keys(const Map<K, V>& m) {
    std::vector<K> keys;
    if (!m.data) {
        return keys;
    }
    keys.reserve(m.data->size());
    for (const auto& item : *m.data) {
        keys.push_back(item.first);
    }
    std::sort(keys.begin(), keys.end());
    return keys;
}

// fmt prints map keys in sorted order. keeping that rule in the writer means
// differential tests never depend on hash layout.
template <typename K, typename V>
inline void write_value(std::ostream& out, const Map<K, V>& m) {
    out << "map[";
    if (!m.data) {
        out << ']';
        return;
    }
    std::vector<const K*> keys;
    keys.reserve(m.data->size());
    for (const auto& item : *m.data) {
        keys.push_back(&item.first);
    }
    std::sort(keys.begin(), keys.end(),
              [](const K* a, const K* b) { return *a < *b; });
    bool first = true;
    for (const K* key : keys) {
        if (!first) {
            out << ' ';
        }
        first = false;
        write_value(out, *key);
        out << ':';
        write_value(out, m.data->at(*key));
    }
    out << ']';
}

template <typename K, typename V>
inline std::string format_value(const format_spec& spec, const Map<K, V>& m) {
    std::ostringstream out;
    write_value(out, m);
    if (spec.verb == 'v') {
        return pad_field(out.str(), spec.left, false, spec.width);
    }
    return std::string("%!") + spec.verb + "(map=" + out.str() + ")";
}

// a pointer to a map prints like the map with a leading &, matching fmt.
template <typename K, typename V>
inline void write_value(std::ostream& out, Map<K, V>* m) {
    if (m == nullptr) {
        out << "<nil>";
        return;
    }
    out << '&';
    write_value(out, *m);
}

// strings package, backed by std::string and its algorithms.
inline bool strings_contains(const std::string& s, const std::string& sub) {
    return s.find(sub) != std::string::npos;
}

inline bool strings_has_prefix(const std::string& s,
                               const std::string& prefix) {
    return s.size() >= prefix.size()
        && s.compare(0, prefix.size(), prefix) == 0;
}

inline bool strings_has_suffix(const std::string& s,
                               const std::string& suffix) {
    return s.size() >= suffix.size()
        && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

inline std::int64_t strings_index(const std::string& s,
                                  const std::string& sub) {
    const std::size_t at = s.find(sub);
    if (at == std::string::npos) {
        return -1;
    }
    return static_cast<std::int64_t>(at);
}

inline std::int64_t strings_compare(const std::string& a,
                                    const std::string& b) {
    const int result = a.compare(b);
    if (result < 0) {
        return -1;
    }
    if (result > 0) {
        return 1;
    }
    return 0;
}

inline std::string strings_to_upper(const std::string& s) {
    std::string out = s;
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char ch) {
        return static_cast<char>(std::toupper(ch));
    });
    return out;
}

inline std::string strings_to_lower(const std::string& s) {
    std::string out = s;
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return out;
}

inline std::string strings_trim_space(const std::string& s) {
    std::size_t first = 0;
    while (first < s.size()
           && std::isspace(static_cast<unsigned char>(s[first]))) {
        first += 1;
    }
    std::size_t last = s.size();
    while (last > first
           && std::isspace(static_cast<unsigned char>(s[last - 1]))) {
        last -= 1;
    }
    return s.substr(first, last - first);
}

inline std::string strings_repeat(const std::string& s, std::int64_t count) {
    if (count < 0) {
        panic("strings: negative Repeat count");
    }
    std::string out;
    if (s.empty() || count == 0) {
        return out;
    }
    const std::size_t n = static_cast<std::size_t>(count);
    out.reserve(s.size() * n);
    std::size_t i = 0;
    while (i < n) {
        out += s;
        i += 1;
    }
    return out;
}

inline std::string strings_replace(const std::string& s,
                                   const std::string& old_text,
                                   const std::string& new_text,
                                   std::int64_t count) {
    if (count < 0) {
        count = std::numeric_limits<std::int64_t>::max();
    }
    if (old_text.empty()) {
        std::string out;
        std::size_t pos = 0;
        std::int64_t used = 0;
        while (pos < s.size() && used < count) {
            std::int64_t cp = 0;
            const std::size_t width = decode_rune(s, pos, cp);
            out += new_text;
            out.append(s, pos, width);
            pos += width == 0 ? 1 : width;
            used += 1;
        }
        out.append(s, pos, std::string::npos);
        return out;
    }
    std::string out;
    std::size_t pos = 0;
    std::int64_t used = 0;
    while (used < count) {
        const std::size_t at = s.find(old_text, pos);
        if (at == std::string::npos) {
            break;
        }
        out.append(s, pos, at - pos);
        out += new_text;
        pos = at + old_text.size();
        used += 1;
    }
    out.append(s, pos, std::string::npos);
    return out;
}

inline Slice<std::string> strings_split(const std::string& s,
                                        const std::string& sep) {
    std::vector<std::string> out;
    if (sep.empty()) {
        std::size_t pos = 0;
        while (pos < s.size()) {
            std::int64_t cp = 0;
            const std::size_t width = decode_rune(s, pos, cp);
            const std::size_t step = width == 0 ? 1 : width;
            out.push_back(s.substr(pos, step));
            pos += step;
        }
    } else {
        std::size_t pos = 0;
        while (true) {
            const std::size_t at = s.find(sep, pos);
            if (at == std::string::npos) {
                out.push_back(s.substr(pos));
                break;
            }
            out.push_back(s.substr(pos, at - pos));
            pos = at + sep.size();
        }
    }
    const std::size_t n = out.size();
    return Slice<std::string>(
        std::make_shared<std::vector<std::string>>(std::move(out)), 0, n, n);
}

inline Slice<std::string> strings_fields(const std::string& s) {
    std::vector<std::string> out;
    std::size_t i = 0;
    while (i < s.size()) {
        while (i < s.size()
               && std::isspace(static_cast<unsigned char>(s[i]))) {
            i += 1;
        }
        const std::size_t start = i;
        while (i < s.size()
               && !std::isspace(static_cast<unsigned char>(s[i]))) {
            i += 1;
        }
        if (i > start) {
            out.push_back(s.substr(start, i - start));
        }
    }
    const std::size_t n = out.size();
    return Slice<std::string>(
        std::make_shared<std::vector<std::string>>(std::move(out)), 0, n, n);
}

inline std::string strings_join(const Slice<std::string>& parts,
                                const std::string& sep) {
    std::string out;
    std::size_t i = 0;
    while (i < parts.len) {
        if (i > 0) {
            out += sep;
        }
        out += parts[i];
        i += 1;
    }
    return out;
}

inline std::int64_t strings_count(const std::string& s,
                                  const std::string& sub) {
    if (sub.empty()) {
        return static_cast<std::int64_t>(s.size()) + 1;
    }
    std::int64_t total = 0;
    std::size_t pos = 0;
    while (true) {
        const std::size_t at = s.find(sub, pos);
        if (at == std::string::npos) {
            break;
        }
        total += 1;
        pos = at + sub.size();
    }
    return total;
}

inline std::int64_t strings_last_index(const std::string& s,
                                       const std::string& sub) {
    const std::size_t at = s.rfind(sub);
    if (at == std::string::npos) {
        return -1;
    }
    return static_cast<std::int64_t>(at);
}

inline std::string strings_trim_set(const std::string& s,
                                    const std::string& cutset,
                                    bool from_left, bool from_right) {
    std::size_t first = 0;
    std::size_t last = s.size();
    if (from_left) {
        while (first < last && cutset.find(s[first]) != std::string::npos) {
            first += 1;
        }
    }
    if (from_right) {
        while (last > first && cutset.find(s[last - 1]) != std::string::npos) {
            last -= 1;
        }
    }
    return s.substr(first, last - first);
}

inline std::string strings_trim(const std::string& s,
                                const std::string& cutset) {
    return strings_trim_set(s, cutset, true, true);
}

inline std::string strings_trim_left(const std::string& s,
                                     const std::string& cutset) {
    return strings_trim_set(s, cutset, true, false);
}

inline std::string strings_trim_right(const std::string& s,
                                      const std::string& cutset) {
    return strings_trim_set(s, cutset, false, true);
}

inline Slice<std::string> strings_split_n(const std::string& s,
                                          const std::string& sep,
                                          std::int64_t n) {
    if (n == 0) {
        return Slice<std::string>();
    }
    if (n < 0) {
        return strings_split(s, sep);
    }
    std::vector<std::string> out;
    if (sep.empty()) {
        const Slice<std::string> all = strings_split(s, sep);
        const std::size_t limit = all.len < static_cast<std::size_t>(n)
            ? all.len : static_cast<std::size_t>(n);
        std::size_t i = 0;
        while (i < limit) {
            out.push_back(all[i]);
            i += 1;
        }
    } else {
        std::size_t pos = 0;
        std::int64_t left = n - 1;
        while (left > 0) {
            const std::size_t at = s.find(sep, pos);
            if (at == std::string::npos) {
                break;
            }
            out.push_back(s.substr(pos, at - pos));
            pos = at + sep.size();
            left -= 1;
        }
        out.push_back(s.substr(pos));
    }
    const std::size_t count = out.size();
    return Slice<std::string>(
        std::make_shared<std::vector<std::string>>(std::move(out)), 0, count,
        count);
}

inline std::string strings_replace_all(const std::string& s,
                                       const std::string& old_text,
                                       const std::string& new_text) {
    return strings_replace(s, old_text, new_text, -1);
}

// strings.Map applies a rune function to every rune. a negative result drops
// the rune, matching go. the output is rebuilt as utf-8 so multi-byte input is
// handled correctly.
inline std::string strings_map(
    const std::function<std::int32_t(std::int32_t)>& f,
    const std::string& s) {
    std::string out;
    std::size_t at = 0;
    while (at < s.size()) {
        std::int64_t cp = 0;
        std::size_t w = decode_rune(s, at, cp);
        if (w == 0) {
            cp = 0xfffd;
            w = 1;
        }
        const std::int32_t mapped = f(static_cast<std::int32_t>(cp));
        if (mapped >= 0) {
            append_rune(out, mapped);
        }
        at += w;
    }
    return out;
}

// strings.IndexFunc returns the byte offset of the first rune that satisfies
// the predicate, or -1 when none does.
inline std::int64_t strings_index_func(
    const std::string& s, const std::function<bool(std::int32_t)>& f) {
    std::size_t at = 0;
    while (at < s.size()) {
        std::int64_t cp = 0;
        std::size_t w = decode_rune(s, at, cp);
        if (w == 0) {
            cp = 0xfffd;
            w = 1;
        }
        if (f(static_cast<std::int32_t>(cp))) {
            return static_cast<std::int64_t>(at);
        }
        at += w;
    }
    return -1;
}

// strings.FieldsFunc splits around every rune that satisfies the predicate and
// never yields empty fields, the same shape as strings.Fields.
inline Slice<std::string> strings_fields_func(
    const std::string& s, const std::function<bool(std::int32_t)>& f) {
    auto out = std::make_shared<std::vector<std::string>>();
    std::string cur;
    std::size_t at = 0;
    while (at < s.size()) {
        std::int64_t cp = 0;
        std::size_t w = decode_rune(s, at, cp);
        if (w == 0) {
            cp = 0xfffd;
            w = 1;
        }
        if (f(static_cast<std::int32_t>(cp))) {
            if (!cur.empty()) {
                out->push_back(cur);
                cur.clear();
            }
        } else {
            cur.append(s, at, w);
        }
        at += w;
    }
    if (!cur.empty()) {
        out->push_back(cur);
    }
    const std::size_t n = out->size();
    return Slice<std::string>(out, 0, n, n);
}

inline bool strings_contains_rune(const std::string& s, std::int32_t r) {
    std::size_t at = 0;
    while (at < s.size()) {
        std::int64_t cp = 0;
        std::size_t w = decode_rune(s, at, cp);
        if (w == 0) {
            cp = 0xfffd;
            w = 1;
        }
        if (cp == r) {
            return true;
        }
        at += w;
    }
    return false;
}

inline std::int64_t strings_index_rune(const std::string& s, std::int32_t r) {
    std::size_t at = 0;
    while (at < s.size()) {
        std::int64_t cp = 0;
        std::size_t w = decode_rune(s, at, cp);
        if (w == 0) {
            cp = 0xfffd;
            w = 1;
        }
        if (cp == r) {
            return static_cast<std::int64_t>(at);
        }
        at += w;
    }
    return -1;
}

inline std::int64_t strings_index_byte(const std::string& s,
                                       std::int64_t c) {
    const std::size_t at = s.find(static_cast<char>(c));
    return at == std::string::npos ? -1 : static_cast<std::int64_t>(at);
}

inline std::int64_t strings_last_index_byte(const std::string& s,
                                            std::int64_t c) {
    const std::size_t at = s.rfind(static_cast<char>(c));
    return at == std::string::npos ? -1 : static_cast<std::int64_t>(at);
}

inline std::string strings_trim_prefix(const std::string& s,
                                       const std::string& prefix) {
    if (s.size() >= prefix.size()
        && s.compare(0, prefix.size(), prefix) == 0) {
        return s.substr(prefix.size());
    }
    return s;
}

inline std::string strings_trim_suffix(const std::string& s,
                                       const std::string& suffix) {
    if (s.size() >= suffix.size()
        && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0) {
        return s.substr(0, s.size() - suffix.size());
    }
    return s;
}

// strings.ContainsAny reports whether any rune in s appears in chars.
inline bool strings_contains_any(const std::string& s,
                                 const std::string& chars) {
    std::size_t at = 0;
    while (at < s.size()) {
        std::int64_t cp = 0;
        std::size_t w = decode_rune(s, at, cp);
        if (w == 0) {
            cp = 0xfffd;
            w = 1;
        }
        if (strings_contains_rune(chars, static_cast<std::int32_t>(cp))) {
            return true;
        }
        at += w;
    }
    return false;
}

inline std::int32_t strings_fold_rune(std::int32_t r) {
    if (r >= 'A' && r <= 'Z') {
        return r + 32;
    }
    if (r >= 0x00c0 && r <= 0x00de && r != 0x00d7) {
        return r + 32;
    }
    return r;
}

inline bool strings_equal_fold(const std::string& a, const std::string& b) {
    std::size_t i = 0;
    std::size_t j = 0;
    while (i < a.size() && j < b.size()) {
        std::int64_t ca = 0;
        std::int64_t cb = 0;
        const std::size_t wa = decode_rune(a, i, ca);
        const std::size_t wb = decode_rune(b, j, cb);
        if (wa == 0 || wb == 0) {
            return false;
        }
        if (strings_fold_rune(static_cast<std::int32_t>(ca))
            != strings_fold_rune(static_cast<std::int32_t>(cb))) {
            return false;
        }
        i += wa;
        j += wb;
    }
    return i == a.size() && j == b.size();
}

inline std::string strings_to_title(const std::string& s) {
    std::string out;
    std::size_t at = 0;
    while (at < s.size()) {
        std::int64_t cp = 0;
        std::size_t w = decode_rune(s, at, cp);
        if (w == 0) {
            cp = 0xfffd;
            w = 1;
        }
        std::int32_t rune = static_cast<std::int32_t>(cp);
        if (rune >= 'a' && rune <= 'z') {
            rune -= 32;
        }
        append_rune(out, rune);
        at += w;
    }
    return out;
}

inline std::tuple<std::string, std::string, bool> strings_cut(
    const std::string& s, const std::string& sep) {
    const std::size_t at = s.find(sep);
    if (at == std::string::npos) {
        return std::make_tuple(s, std::string(), false);
    }
    return std::make_tuple(s.substr(0, at), s.substr(at + sep.size()), true);
}

inline std::tuple<std::string, bool> strings_cut_prefix(
    const std::string& s, const std::string& prefix) {
    if (s.size() >= prefix.size()
        && s.compare(0, prefix.size(), prefix) == 0) {
        return std::make_tuple(s.substr(prefix.size()), true);
    }
    return std::make_tuple(s, false);
}

inline std::tuple<std::string, bool> strings_cut_suffix(
    const std::string& s, const std::string& suffix) {
    if (s.size() >= suffix.size()
        && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0) {
        return std::make_tuple(s.substr(0, s.size() - suffix.size()), true);
    }
    return std::make_tuple(s, false);
}

// strings.SplitAfter keeps the separator attached to the piece before it. an
// empty separator splits into utf-8 sequences, matching strings.Split.
inline Slice<std::string> strings_split_after(const std::string& s,
                                              const std::string& sep) {
    auto out = std::make_shared<std::vector<std::string>>();
    if (sep.empty()) {
        std::size_t at = 0;
        while (at < s.size()) {
            std::int64_t cp = 0;
            std::size_t w = decode_rune(s, at, cp);
            if (w == 0) {
                w = 1;
            }
            out->push_back(s.substr(at, w));
            at += w;
        }
        const std::size_t n = out->size();
        return Slice<std::string>(out, 0, n, n);
    }
    std::size_t last = 0;
    while (true) {
        const std::size_t at = s.find(sep, last);
        if (at == std::string::npos) {
            break;
        }
        out->push_back(s.substr(last, at - last + sep.size()));
        last = at + sep.size();
    }
    out->push_back(s.substr(last));
    const std::size_t n = out->size();
    return Slice<std::string>(out, 0, n, n);
}

inline Slice<std::string> strings_split_after_n(const std::string& s,
                                                const std::string& sep,
                                                std::int64_t count) {
    if (count == 0) {
        return Slice<std::string>();
    }
    if (count < 0) {
        return strings_split_after(s, sep);
    }
    auto out = std::make_shared<std::vector<std::string>>();
    if (sep.empty()) {
        std::size_t at = 0;
        while (at < s.size() && static_cast<std::int64_t>(out->size())
                                    < count - 1) {
            std::int64_t cp = 0;
            std::size_t w = decode_rune(s, at, cp);
            if (w == 0) {
                w = 1;
            }
            out->push_back(s.substr(at, w));
            at += w;
        }
        out->push_back(s.substr(at));
        const std::size_t n = out->size();
        return Slice<std::string>(out, 0, n, n);
    }
    std::size_t last = 0;
    while (static_cast<std::int64_t>(out->size()) < count - 1) {
        const std::size_t at = s.find(sep, last);
        if (at == std::string::npos) {
            break;
        }
        out->push_back(s.substr(last, at - last + sep.size()));
        last = at + sep.size();
    }
    out->push_back(s.substr(last));
    const std::size_t n = out->size();
    return Slice<std::string>(out, 0, n, n);
}

// bytes package, backed by std::vector<uint8_t> through the slice header.
inline std::vector<std::uint8_t> bytes_data(const Slice<std::uint8_t>& s) {
    std::vector<std::uint8_t> out;
    out.reserve(s.len);
    std::size_t i = 0;
    while (i < s.len) {
        out.push_back(s[i]);
        i += 1;
    }
    return out;
}

inline Slice<std::uint8_t> bytes_from_vector(std::vector<std::uint8_t> data) {
    const std::size_t n = data.size();
    return Slice<std::uint8_t>(
        std::make_shared<std::vector<std::uint8_t>>(std::move(data)), 0, n, n);
}

inline bool bytes_equal(const Slice<std::uint8_t>& a,
                        const Slice<std::uint8_t>& b) {
    if (a.len != b.len) {
        return false;
    }
    const std::vector<std::uint8_t> left = bytes_data(a);
    const std::vector<std::uint8_t> right = bytes_data(b);
    return std::equal(left.begin(), left.end(), right.begin());
}

inline std::int64_t bytes_compare(const Slice<std::uint8_t>& a,
                                  const Slice<std::uint8_t>& b) {
    const std::vector<std::uint8_t> left = bytes_data(a);
    const std::vector<std::uint8_t> right = bytes_data(b);
    if (left < right) {
        return -1;
    }
    if (left > right) {
        return 1;
    }
    return 0;
}

inline bool bytes_contains(const Slice<std::uint8_t>& a,
                           const Slice<std::uint8_t>& b) {
    const std::vector<std::uint8_t> haystack = bytes_data(a);
    const std::vector<std::uint8_t> needle = bytes_data(b);
    if (needle.empty()) {
        return true;
    }
    return std::search(haystack.begin(), haystack.end(), needle.begin(),
                       needle.end()) != haystack.end();
}

inline Slice<std::uint8_t> bytes_repeat(const Slice<std::uint8_t>& s,
                                        std::int64_t count) {
    if (count < 0) {
        panic("bytes: negative Repeat count");
    }
    const std::vector<std::uint8_t> once = bytes_data(s);
    std::vector<std::uint8_t> out;
    if (once.empty() || count == 0) {
        return bytes_from_vector(std::move(out));
    }
    const std::size_t n = static_cast<std::size_t>(count);
    out.reserve(once.size() * n);
    std::size_t i = 0;
    while (i < n) {
        out.insert(out.end(), once.begin(), once.end());
        i += 1;
    }
    return bytes_from_vector(std::move(out));
}

inline std::int64_t bytes_count(const Slice<std::uint8_t>& s,
                                const Slice<std::uint8_t>& sub) {
    const std::vector<std::uint8_t> haystack = bytes_data(s);
    const std::vector<std::uint8_t> needle = bytes_data(sub);
    if (needle.empty()) {
        return static_cast<std::int64_t>(haystack.size()) + 1;
    }
    std::int64_t total = 0;
    std::size_t pos = 0;
    while (true) {
        const auto at = std::search(haystack.begin() + pos, haystack.end(),
                                    needle.begin(), needle.end());
        if (at == haystack.end()) {
            break;
        }
        total += 1;
        pos = static_cast<std::size_t>(at - haystack.begin()) + needle.size();
    }
    return total;
}

inline std::int64_t bytes_last_index(const Slice<std::uint8_t>& s,
                                     const Slice<std::uint8_t>& sub) {
    const std::vector<std::uint8_t> haystack = bytes_data(s);
    const std::vector<std::uint8_t> needle = bytes_data(sub);
    if (needle.empty()) {
        return static_cast<std::int64_t>(haystack.size());
    }
    for (std::size_t pos = haystack.size(); pos >= needle.size(); pos -= 1) {
        const auto at = haystack.begin() + (pos - needle.size());
        if (std::equal(needle.begin(), needle.end(), at)) {
            return static_cast<std::int64_t>(pos - needle.size());
        }
        if (pos == needle.size()) {
            break;
        }
    }
    return -1;
}

inline Slice<Slice<std::uint8_t>> bytes_split(
    const Slice<std::uint8_t>& s, const Slice<std::uint8_t>& sep) {
    const Slice<std::string> parts =
        strings_split(string_from_bytes(s), string_from_bytes(sep));
    auto out = std::make_shared<std::vector<Slice<std::uint8_t>>>();
    std::size_t i = 0;
    while (i < parts.len) {
        out->push_back(bytes_from_string(parts[i]));
        i += 1;
    }
    const std::size_t n = out->size();
    return Slice<Slice<std::uint8_t>>(out, 0, n, n);
}

inline Slice<std::uint8_t> bytes_join(
    const Slice<Slice<std::uint8_t>>& parts,
    const Slice<std::uint8_t>& sep) {
    std::string out;
    const std::string between = string_from_bytes(sep);
    std::size_t i = 0;
    while (i < parts.len) {
        if (i != 0) {
            out += between;
        }
        out += string_from_bytes(parts[i]);
        i += 1;
    }
    return bytes_from_string(out);
}

inline Slice<Slice<std::uint8_t>> bytes_fields(
    const Slice<std::uint8_t>& s) {
    const Slice<std::string> parts = strings_fields(string_from_bytes(s));
    auto out = std::make_shared<std::vector<Slice<std::uint8_t>>>();
    std::size_t i = 0;
    while (i < parts.len) {
        out->push_back(bytes_from_string(parts[i]));
        i += 1;
    }
    const std::size_t n = out->size();
    return Slice<Slice<std::uint8_t>>(out, 0, n, n);
}

inline Slice<std::uint8_t> bytes_trim_space(const Slice<std::uint8_t>& s) {
    return bytes_from_string(strings_trim_space(string_from_bytes(s)));
}

inline std::int64_t bytes_index(const Slice<std::uint8_t>& s,
                                const Slice<std::uint8_t>& sub) {
    return strings_index(string_from_bytes(s), string_from_bytes(sub));
}

// os package. the subset covers the file and directory calls a command line
// program needs, all over posix. errors carry go's "op path: reason" shape.
inline std::string os_reason(int code) {
    // go's syscall error text is lower case ("no such file or directory"),
    // while strerror capitalises the first word on glibc.
    std::string reason = std::strerror(code);
    if (!reason.empty() && reason[0] >= 'A' && reason[0] <= 'Z') {
        reason[0] = static_cast<char>(reason[0] - 'A' + 'a');
    }
    return reason;
}

inline Error os_error(const std::string& op, const std::string& path,
                      int code) {
    return new_error(op + " " + path + ": " + os_reason(code));
}

inline std::tuple<Slice<std::uint8_t>, Error> os_read_file(
    const std::string& name) {
    std::FILE* f = std::fopen(name.c_str(), "rb");
    if (f == nullptr) {
        return std::make_tuple(Slice<std::uint8_t>(),
                               os_error("open", name, errno));
    }
    std::vector<std::uint8_t> data;
    char buf[65536];
    while (true) {
        const std::size_t n = std::fread(buf, 1, sizeof(buf), f);
        if (n > 0) {
            data.insert(data.end(), buf, buf + n);
        }
        if (n < sizeof(buf)) {
            break;
        }
    }
    const bool bad = std::ferror(f) != 0;
    const int code = errno;
    std::fclose(f);
    if (bad) {
        return std::make_tuple(Slice<std::uint8_t>(),
                               os_error("read", name, code));
    }
    return std::make_tuple(bytes_from_vector(std::move(data)), Error{});
}

inline Error os_write_file(const std::string& name,
                           const Slice<std::uint8_t>& data,
                           std::int64_t perm) {
    const int fd = ::open(name.c_str(), O_WRONLY | O_CREAT | O_TRUNC,
                          static_cast<mode_t>(perm));
    if (fd < 0) {
        return os_error("open", name, errno);
    }
    std::FILE* f = ::fdopen(fd, "wb");
    if (f == nullptr) {
        const int code = errno;
        ::close(fd);
        return os_error("open", name, code);
    }
    const std::vector<std::uint8_t> bytes = bytes_data(data);
    const std::size_t wrote = bytes.empty()
        ? 0
        : std::fwrite(bytes.data(), 1, bytes.size(), f);
    const bool short_write = wrote != bytes.size();
    const int code = errno;
    const int closed = std::fclose(f);
    if (short_write) {
        return os_error("write", name, code);
    }
    if (closed != 0) {
        return os_error("close", name, errno);
    }
    return Error{};
}

inline Error os_mkdir(const std::string& path, std::int64_t perm) {
    if (::mkdir(path.c_str(), static_cast<mode_t>(perm)) != 0) {
        return os_error("mkdir", path, errno);
    }
    return Error{};
}

inline Error os_mkdir_all(const std::string& path, std::int64_t perm) {
    if (path.empty()) {
        return os_error("mkdir", path, ENOENT);
    }
    std::string cur;
    std::size_t i = 0;
    if (path[0] == '/') {
        cur = "/";
        i = 1;
    }
    while (i <= path.size()) {
        std::size_t next = path.find('/', i);
        if (next == std::string::npos) {
            next = path.size();
        }
        const std::string part = path.substr(i, next - i);
        if (!part.empty()) {
            if (!cur.empty() && cur.back() != '/') {
                cur += '/';
            }
            cur += part;
            struct stat st;
            if (::stat(cur.c_str(), &st) == 0) {
                if (!S_ISDIR(st.st_mode)) {
                    return os_error("mkdir", cur, ENOTDIR);
                }
            } else if (::mkdir(cur.c_str(), static_cast<mode_t>(perm)) != 0
                       && errno != EEXIST) {
                return os_error("mkdir", cur, errno);
            }
        }
        i = next + 1;
    }
    return Error{};
}

inline Error os_remove(const std::string& path) {
    if (::remove(path.c_str()) != 0) {
        return os_error("remove", path, errno);
    }
    return Error{};
}

inline Error os_remove_all(const std::string& path);

inline Error os_remove_all_dir(const std::string& path) {
    DIR* dir = ::opendir(path.c_str());
    if (dir == nullptr) {
        return os_error("open", path, errno);
    }
    struct dirent* entry = nullptr;
    while ((entry = ::readdir(dir)) != nullptr) {
        const std::string name = entry->d_name;
        if (name == "." || name == "..") {
            continue;
        }
        const Error sub = os_remove_all(path + "/" + name);
        if (!sub.is_nil()) {
            ::closedir(dir);
            return sub;
        }
    }
    ::closedir(dir);
    if (::rmdir(path.c_str()) != 0) {
        return os_error("remove", path, errno);
    }
    return Error{};
}

inline Error os_remove_all(const std::string& path) {
    struct stat st;
    if (::lstat(path.c_str(), &st) != 0) {
        if (errno == ENOENT) {
            return Error{};
        }
        return os_error("lstat", path, errno);
    }
    if (!S_ISDIR(st.st_mode)) {
        if (::unlink(path.c_str()) != 0) {
            return os_error("remove", path, errno);
        }
        return Error{};
    }
    return os_remove_all_dir(path);
}

inline Error os_rename(const std::string& from, const std::string& to) {
    if (::rename(from.c_str(), to.c_str()) != 0) {
        return os_error("rename", from + " " + to, errno);
    }
    return Error{};
}

inline std::tuple<std::string, Error> os_getwd() {
    std::vector<char> buf(4096);
    while (::getcwd(buf.data(), buf.size()) == nullptr) {
        if (errno != ERANGE) {
            return std::make_tuple(std::string(), os_error("getwd", ".", errno));
        }
        buf.resize(buf.size() * 2);
    }
    return std::make_tuple(std::string(buf.data()), Error{});
}

inline Error os_chdir(const std::string& path) {
    if (::chdir(path.c_str()) != 0) {
        return os_error("chdir", path, errno);
    }
    return Error{};
}

inline std::string os_temp_dir() {
    const char* value = std::getenv("TMPDIR");
    return value != nullptr && value[0] != '\0' ? std::string(value)
                                                : std::string("/tmp");
}

inline std::vector<std::string>& os_arg_store() {
    static std::vector<std::string> args;
    return args;
}

inline void os_set_args(int argc, char** argv) {
    std::vector<std::string>& args = os_arg_store();
    args.clear();
    int i = 0;
    while (i < argc) {
        args.push_back(std::string(argv[i]));
        i += 1;
    }
}

inline Slice<std::string> os_args() {
    const std::vector<std::string>& args = os_arg_store();
    auto buf = std::make_shared<std::vector<std::string>>(args);
    return Slice<std::string>(buf, 0, buf->size(), buf->size());
}

inline std::tuple<std::string, Error> os_hostname() {
    char buf[256];
    if (::gethostname(buf, sizeof(buf)) != 0) {
        return std::make_tuple(std::string(), new_error(os_reason(errno)));
    }
    buf[sizeof(buf) - 1] = '\0';
    return std::make_tuple(std::string(buf), Error{});
}

inline std::tuple<std::string, Error> os_user_home_dir() {
    const char* home = std::getenv("HOME");
    if (home == nullptr || home[0] == '\0') {
        return std::make_tuple(std::string(),
                               new_error("$HOME is not defined"));
    }
    return std::make_tuple(std::string(home), Error{});
}

inline std::tuple<std::string, Error> os_executable() {
    std::vector<char> buf(4096);
    while (true) {
        const ssize_t n = ::readlink("/proc/self/exe", buf.data(),
                                     buf.size() - 1);
        if (n < 0) {
            return std::make_tuple(std::string(), new_error(os_reason(errno)));
        }
        if (static_cast<std::size_t>(n) < buf.size() - 1) {
            buf[static_cast<std::size_t>(n)] = '\0';
            return std::make_tuple(std::string(buf.data()), Error{});
        }
        buf.resize(buf.size() * 2);
    }
}

inline Error os_setenv(const std::string& key, const std::string& value) {
    if (key.empty() || key.find('=') != std::string::npos
        || key.find('\0') != std::string::npos) {
        return new_error("setenv: invalid argument");
    }
    if (::setenv(key.c_str(), value.c_str(), 1) != 0) {
        return os_error("setenv", key, errno);
    }
    return Error{};
}

inline Error os_unsetenv(const std::string& key) {
    if (key.empty() || key.find('=') != std::string::npos
        || key.find('\0') != std::string::npos) {
        return new_error("unsetenv: invalid argument");
    }
    if (::unsetenv(key.c_str()) != 0) {
        return os_error("unsetenv", key, errno);
    }
    return Error{};
}

inline Slice<std::string> os_environ() {
    auto buf = std::make_shared<std::vector<std::string>>();
    char** entry = ::environ;
    while (entry != nullptr && *entry != nullptr) {
        buf->push_back(std::string(*entry));
        entry += 1;
    }
    return Slice<std::string>(buf, 0, buf->size(), buf->size());
}

// time package. durations are nanoseconds, the same unit go stores in a
// time.Duration. Sleep is the only call that does not need a Time value.
inline void time_sleep(std::int64_t ns) {
    if (ns > 0) {
        std::this_thread::sleep_for(std::chrono::nanoseconds(ns));
    }
}

// unicode package. the classification follows go for ascii and the latin-1
// letters, which covers the text a command line tool usually validates. a
// rune outside those ranges is not classified as a letter or digit.
inline bool unicode_is_letter(std::int32_t r) {
    if ((r >= 'a' && r <= 'z') || (r >= 'A' && r <= 'Z')) {
        return true;
    }
    return (r >= 0x00c0 && r <= 0x00d6) || (r >= 0x00d8 && r <= 0x00f6)
        || (r >= 0x00f8 && r <= 0x00ff);
}

inline bool unicode_is_digit(std::int32_t r) {
    return r >= '0' && r <= '9';
}

inline bool unicode_is_space(std::int32_t r) {
    return r == ' ' || r == '\t' || r == '\n' || r == '\r' || r == '\v'
        || r == '\f' || r == 0x0085 || r == 0x00a0;
}

inline bool unicode_is_upper(std::int32_t r) {
    return (r >= 'A' && r <= 'Z') || (r >= 0x00c0 && r <= 0x00d6)
        || (r >= 0x00d8 && r <= 0x00de);
}

inline bool unicode_is_lower(std::int32_t r) {
    return (r >= 'a' && r <= 'z') || (r >= 0x00df && r <= 0x00f6)
        || (r >= 0x00f8 && r <= 0x00ff);
}

inline bool unicode_is_punct(std::int32_t r) {
    return (r >= '!' && r <= '/') || (r >= ':' && r <= '@')
        || (r >= '[' && r <= '`') || (r >= '{' && r <= '~');
}

inline bool unicode_is_control(std::int32_t r) {
    return (r >= 0 && r < 0x20) || r == 0x7f;
}

inline bool unicode_is_print(std::int32_t r) {
    return r >= 0x20 && r != 0x7f;
}

inline std::int32_t unicode_to_upper(std::int32_t r) {
    if (r >= 'a' && r <= 'z') {
        return r - 32;
    }
    if (r >= 0x00e0 && r <= 0x00fe && r != 0x00f7) {
        return r - 32;
    }
    return r;
}

inline std::int32_t unicode_to_lower(std::int32_t r) {
    if (r >= 'A' && r <= 'Z') {
        return r + 32;
    }
    if (r >= 0x00c0 && r <= 0x00de && r != 0x00d7) {
        return r + 32;
    }
    return r;
}

inline std::int32_t unicode_to_title(std::int32_t r) {
    return unicode_to_upper(r);
}

// encoding/hex. DecodeString mirrors go's diagnostics for an odd length and
// for the first non hexadecimal byte.
inline std::string hex_encode(const Slice<std::uint8_t>& data) {
    static const char* digits = "0123456789abcdef";
    std::string out;
    out.reserve(data.len * 2);
    std::size_t i = 0;
    while (i < data.len) {
        const std::uint8_t b = data[i];
        out.push_back(digits[b >> 4]);
        out.push_back(digits[b & 0x0f]);
        i += 1;
    }
    return out;
}

inline std::tuple<Slice<std::uint8_t>, Error> hex_decode(
    const std::string& s) {
    const auto bad_byte = [](char c) {
        const int code = static_cast<unsigned char>(c);
        return new_error("encoding/hex: invalid byte: U+"
            + sprintf("%04X", code) + " " + quote_rune(code));
    };
    if (s.size() % 2 != 0) {
        return std::make_tuple(Slice<std::uint8_t>(),
            new_error("encoding/hex: odd length hex string"));
    }
    std::vector<std::uint8_t> out;
    out.reserve(s.size() / 2);
    std::size_t i = 0;
    while (i < s.size()) {
        const auto nibble = [](char c) -> int {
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
        };
        const int hi = nibble(s[i]);
        if (hi < 0) {
            return std::make_tuple(Slice<std::uint8_t>(), bad_byte(s[i]));
        }
        const int lo = nibble(s[i + 1]);
        if (lo < 0) {
            return std::make_tuple(Slice<std::uint8_t>(), bad_byte(s[i + 1]));
        }
        out.push_back(static_cast<std::uint8_t>((hi << 4) | lo));
        i += 2;
    }
    return std::make_tuple(bytes_from_vector(std::move(out)), Error{});
}

// encoding/base64. the standard and url alphabets share one loop; raw means
// no '=' padding. DecodeString reports the first bad byte with go's text.
inline const char* base64_alphabet(bool url) {
    return url
        ? "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_"
        : "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
}

inline std::string base64_encode_run(const Slice<std::uint8_t>& data,
                                     bool url, bool raw) {
    const char* alphabet = base64_alphabet(url);
    std::string out;
    out.reserve((data.len + 2) / 3 * 4);
    std::size_t i = 0;
    while (i + 2 < data.len) {
        const std::uint32_t n = (static_cast<std::uint32_t>(data[i]) << 16)
            | (static_cast<std::uint32_t>(data[i + 1]) << 8)
            | static_cast<std::uint32_t>(data[i + 2]);
        out.push_back(alphabet[(n >> 18) & 0x3f]);
        out.push_back(alphabet[(n >> 12) & 0x3f]);
        out.push_back(alphabet[(n >> 6) & 0x3f]);
        out.push_back(alphabet[n & 0x3f]);
        i += 3;
    }
    const std::size_t rest = data.len - i;
    if (rest == 1) {
        const std::uint32_t n = static_cast<std::uint32_t>(data[i]) << 16;
        out.push_back(alphabet[(n >> 18) & 0x3f]);
        out.push_back(alphabet[(n >> 12) & 0x3f]);
        if (!raw) {
            out += "==";
        }
    } else if (rest == 2) {
        const std::uint32_t n = (static_cast<std::uint32_t>(data[i]) << 16)
            | (static_cast<std::uint32_t>(data[i + 1]) << 8);
        out.push_back(alphabet[(n >> 18) & 0x3f]);
        out.push_back(alphabet[(n >> 12) & 0x3f]);
        out.push_back(alphabet[(n >> 6) & 0x3f]);
        if (!raw) {
            out.push_back('=');
        }
    }
    return out;
}

inline std::tuple<Slice<std::uint8_t>, Error> base64_decode_run(
    const std::string& text, bool url, bool raw) {
    const std::string alphabet = base64_alphabet(url);
    int table[256];
    int i = 0;
    while (i < 256) {
        table[i] = -1;
        i += 1;
    }
    i = 0;
    while (i < 64) {
        table[static_cast<unsigned char>(alphabet[static_cast<std::size_t>(i)])]
            = i;
        i += 1;
    }
    const auto bad = [&text](std::size_t at) {
        return std::make_tuple(Slice<std::uint8_t>(), new_error(
            "illegal base64 data at input byte "
            + sprintf("%d", static_cast<std::int64_t>(at))));
    };
    std::vector<std::uint8_t> out;
    std::uint32_t buffer = 0;
    int bits = 0;
    std::size_t padding = 0;
    std::size_t at = 0;
    while (at < text.size()) {
        const unsigned char c = static_cast<unsigned char>(text[at]);
        if (c == '\r' || c == '\n') {
            at += 1;
            continue;
        }
        if (c == '=') {
            if (raw) {
                return bad(at);
            }
            padding += 1;
            at += 1;
            continue;
        }
        if (padding != 0) {
            return bad(at);
        }
        const int value = table[c];
        if (value < 0) {
            return bad(at);
        }
        buffer = (buffer << 6) | static_cast<std::uint32_t>(value);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out.push_back(static_cast<std::uint8_t>((buffer >> bits) & 0xffu));
        }
        at += 1;
    }
    return std::make_tuple(bytes_from_vector(std::move(out)), Error{});
}

inline std::string base64_encode_std(const Slice<std::uint8_t>& data) {
    return base64_encode_run(data, false, false);
}

inline std::tuple<Slice<std::uint8_t>, Error> base64_decode_std(
    const std::string& text) {
    return base64_decode_run(text, false, false);
}

inline std::string base64_encode_url(const Slice<std::uint8_t>& data) {
    return base64_encode_run(data, true, false);
}

inline std::tuple<Slice<std::uint8_t>, Error> base64_decode_url(
    const std::string& text) {
    return base64_decode_run(text, true, false);
}

// encoding/binary. the little and big endian byte orders share one reader and
// one writer. a slice that is too short panics, matching go's index check.
inline void binary_need(const Slice<std::uint8_t>& b, std::size_t width) {
    if (b.buf == nullptr || b.len < width) {
        panic("runtime error: index out of range");
    }
}

inline std::uint16_t binary_uint16(const Slice<std::uint8_t>& b, bool big) {
    binary_need(b, 2);
    const std::uint16_t b0 = b[0];
    const std::uint16_t b1 = b[1];
    return big ? static_cast<std::uint16_t>((b0 << 8) | b1)
               : static_cast<std::uint16_t>((b1 << 8) | b0);
}

inline std::uint32_t binary_uint32(const Slice<std::uint8_t>& b, bool big) {
    binary_need(b, 4);
    const std::uint32_t b0 = b[0];
    const std::uint32_t b1 = b[1];
    const std::uint32_t b2 = b[2];
    const std::uint32_t b3 = b[3];
    if (big) {
        return (b0 << 24) | (b1 << 16) | (b2 << 8) | b3;
    }
    return (b3 << 24) | (b2 << 16) | (b1 << 8) | b0;
}

inline std::uint64_t binary_uint64(const Slice<std::uint8_t>& b, bool big) {
    binary_need(b, 8);
    std::uint64_t out = 0;
    int i = 0;
    while (i < 8) {
        const unsigned at = big ? static_cast<unsigned>(i)
                                : static_cast<unsigned>(7 - i);
        out = (out << 8) | static_cast<std::uint64_t>(b[at]);
        i += 1;
    }
    return out;
}

inline void binary_put_uint16(Slice<std::uint8_t> b, std::uint16_t v,
                              bool big) {
    binary_need(b, 2);
    if (big) {
        b[0] = static_cast<std::uint8_t>(v >> 8);
        b[1] = static_cast<std::uint8_t>(v);
    } else {
        b[0] = static_cast<std::uint8_t>(v);
        b[1] = static_cast<std::uint8_t>(v >> 8);
    }
}

inline void binary_put_uint32(Slice<std::uint8_t> b, std::uint32_t v,
                              bool big) {
    binary_need(b, 4);
    int i = 0;
    while (i < 4) {
        const unsigned shift = big ? static_cast<unsigned>(24 - 8 * i)
                                   : static_cast<unsigned>(8 * i);
        b[i] = static_cast<std::uint8_t>(v >> shift);
        i += 1;
    }
}

inline void binary_put_uint64(Slice<std::uint8_t> b, std::uint64_t v,
                              bool big) {
    binary_need(b, 8);
    int i = 0;
    while (i < 8) {
        const unsigned shift = big ? static_cast<unsigned>(56 - 8 * i)
                                   : static_cast<unsigned>(8 * i);
        b[i] = static_cast<std::uint8_t>(v >> shift);
        i += 1;
    }
}

// crypto/sha256. the compression function is the fips 180-4 definition, so
// Sum256 matches go without depending on an external crypto library.
inline std::uint32_t sha256_rotr(std::uint32_t x, unsigned n) {
    return (x >> n) | (x << (32 - n));
}

inline std::array<std::uint8_t, 32> sha256_sum256(const Slice<std::uint8_t>& data) {
    static const std::uint32_t k[64] = {
        0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u,
        0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
        0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u,
        0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
        0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu,
        0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
        0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u,
        0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
        0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u,
        0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
        0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u,
        0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
        0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u,
        0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
        0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
        0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u};
    std::uint32_t h[8] = {0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u,
                          0xa54ff53au, 0x510e527fu, 0x9b05688cu,
                          0x1f83d9abu, 0x5be0cd19u};
    std::vector<std::uint8_t> msg;
    msg.reserve(data.len + 72);
    std::size_t i = 0;
    while (i < data.len) {
        msg.push_back(data[i]);
        i += 1;
    }
    const std::uint64_t bit_len = static_cast<std::uint64_t>(data.len) * 8u;
    msg.push_back(0x80);
    while (msg.size() % 64 != 56) {
        msg.push_back(0);
    }
    int shift = 56;
    while (shift >= 0) {
        msg.push_back(static_cast<std::uint8_t>(
            (bit_len >> static_cast<unsigned>(shift)) & 0xffu));
        shift -= 8;
    }
    std::size_t block = 0;
    while (block < msg.size()) {
        std::uint32_t w[64];
        int t = 0;
        while (t < 16) {
            const std::size_t at = block + static_cast<std::size_t>(t) * 4;
            w[t] = (static_cast<std::uint32_t>(msg[at]) << 24)
                | (static_cast<std::uint32_t>(msg[at + 1]) << 16)
                | (static_cast<std::uint32_t>(msg[at + 2]) << 8)
                | static_cast<std::uint32_t>(msg[at + 3]);
            t += 1;
        }
        while (t < 64) {
            const std::uint32_t s0 = sha256_rotr(w[t - 15], 7)
                ^ sha256_rotr(w[t - 15], 18) ^ (w[t - 15] >> 3);
            const std::uint32_t s1 = sha256_rotr(w[t - 2], 17)
                ^ sha256_rotr(w[t - 2], 19) ^ (w[t - 2] >> 10);
            w[t] = w[t - 16] + s0 + w[t - 7] + s1;
            t += 1;
        }
        std::uint32_t a = h[0], b = h[1], c = h[2], d = h[3];
        std::uint32_t e = h[4], f = h[5], g = h[6], hh = h[7];
        t = 0;
        while (t < 64) {
            const std::uint32_t s1 = sha256_rotr(e, 6) ^ sha256_rotr(e, 11)
                ^ sha256_rotr(e, 25);
            const std::uint32_t ch = (e & f) ^ (~e & g);
            const std::uint32_t temp1 = hh + s1 + ch + k[t] + w[t];
            const std::uint32_t s0 = sha256_rotr(a, 2) ^ sha256_rotr(a, 13)
                ^ sha256_rotr(a, 22);
            const std::uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            const std::uint32_t temp2 = s0 + maj;
            hh = g;
            g = f;
            f = e;
            e = d + temp1;
            d = c;
            c = b;
            b = a;
            a = temp1 + temp2;
            t += 1;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d;
        h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
        block += 64;
    }
    std::array<std::uint8_t, 32> out{};
    int j = 0;
    while (j < 8) {
        out[static_cast<std::size_t>(j) * 4] =
            static_cast<std::uint8_t>(h[j] >> 24);
        out[static_cast<std::size_t>(j) * 4 + 1] =
            static_cast<std::uint8_t>(h[j] >> 16);
        out[static_cast<std::size_t>(j) * 4 + 2] =
            static_cast<std::uint8_t>(h[j] >> 8);
        out[static_cast<std::size_t>(j) * 4 + 3] =
            static_cast<std::uint8_t>(h[j]);
        j += 1;
    }
    return out;
}

// crypto/md5. rfc 1321, written out the same way as the sha256 path so the
// subset needs no external crypto library.
inline std::uint32_t md5_rotl(std::uint32_t x, unsigned c) {
    return (x << c) | (x >> (32 - c));
}

inline std::array<std::uint8_t, 16> md5_sum(const Slice<std::uint8_t>& data) {
    static const std::uint32_t shift[64] = {
        7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22,
        5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20,
        4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23,
        6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21};
    static const std::uint32_t table[64] = {
        0xd76aa478u, 0xe8c7b756u, 0x242070dbu, 0xc1bdceeeu,
        0xf57c0fafu, 0x4787c62au, 0xa8304613u, 0xfd469501u,
        0x698098d8u, 0x8b44f7afu, 0xffff5bb1u, 0x895cd7beu,
        0x6b901122u, 0xfd987193u, 0xa679438eu, 0x49b40821u,
        0xf61e2562u, 0xc040b340u, 0x265e5a51u, 0xe9b6c7aau,
        0xd62f105du, 0x02441453u, 0xd8a1e681u, 0xe7d3fbc8u,
        0x21e1cde6u, 0xc33707d6u, 0xf4d50d87u, 0x455a14edu,
        0xa9e3e905u, 0xfcefa3f8u, 0x676f02d9u, 0x8d2a4c8au,
        0xfffa3942u, 0x8771f681u, 0x6d9d6122u, 0xfde5380cu,
        0xa4beea44u, 0x4bdecfa9u, 0xf6bb4b60u, 0xbebfbc70u,
        0x289b7ec6u, 0xeaa127fau, 0xd4ef3085u, 0x04881d05u,
        0xd9d4d039u, 0xe6db99e5u, 0x1fa27cf8u, 0xc4ac5665u,
        0xf4292244u, 0x432aff97u, 0xab9423a7u, 0xfc93a039u,
        0x655b59c3u, 0x8f0ccc92u, 0xffeff47du, 0x85845dd1u,
        0x6fa87e4fu, 0xfe2ce6e0u, 0xa3014314u, 0x4e0811a1u,
        0xf7537e82u, 0xbd3af235u, 0x2ad7d2bbu, 0xeb86d391u};
    std::uint32_t h[4] = {0x67452301u, 0xefcdab89u, 0x98badcfeu,
                          0x10325476u};
    std::vector<std::uint8_t> msg;
    msg.reserve(data.len + 72);
    std::size_t i = 0;
    while (i < data.len) {
        msg.push_back(data[i]);
        i += 1;
    }
    const std::uint64_t bit_len = static_cast<std::uint64_t>(data.len) * 8u;
    msg.push_back(0x80);
    while (msg.size() % 64 != 56) {
        msg.push_back(0);
    }
    int shift_bits = 0;
    while (shift_bits < 64) {
        msg.push_back(static_cast<std::uint8_t>(
            (bit_len >> static_cast<unsigned>(shift_bits)) & 0xffu));
        shift_bits += 8;
    }
    std::size_t block = 0;
    while (block < msg.size()) {
        std::uint32_t m[16];
        int t = 0;
        while (t < 16) {
            const std::size_t at = block + static_cast<std::size_t>(t) * 4;
            m[t] = static_cast<std::uint32_t>(msg[at])
                | (static_cast<std::uint32_t>(msg[at + 1]) << 8)
                | (static_cast<std::uint32_t>(msg[at + 2]) << 16)
                | (static_cast<std::uint32_t>(msg[at + 3]) << 24);
            t += 1;
        }
        std::uint32_t a = h[0], b = h[1], c = h[2], d = h[3];
        t = 0;
        while (t < 64) {
            std::uint32_t f = 0;
            int g = 0;
            if (t < 16) {
                f = (b & c) | (~b & d);
                g = t;
            } else if (t < 32) {
                f = (d & b) | (~d & c);
                g = (5 * t + 1) % 16;
            } else if (t < 48) {
                f = b ^ c ^ d;
                g = (3 * t + 5) % 16;
            } else {
                f = c ^ (b | ~d);
                g = (7 * t) % 16;
            }
            const std::uint32_t next = d;
            d = c;
            c = b;
            b = b + md5_rotl(a + f + table[t] + m[g], shift[t]);
            a = next;
            t += 1;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d;
        block += 64;
    }
    std::array<std::uint8_t, 16> out{};
    int j = 0;
    while (j < 4) {
        out[static_cast<std::size_t>(j) * 4] =
            static_cast<std::uint8_t>(h[j]);
        out[static_cast<std::size_t>(j) * 4 + 1] =
            static_cast<std::uint8_t>(h[j] >> 8);
        out[static_cast<std::size_t>(j) * 4 + 2] =
            static_cast<std::uint8_t>(h[j] >> 16);
        out[static_cast<std::size_t>(j) * 4 + 3] =
            static_cast<std::uint8_t>(h[j] >> 24);
        j += 1;
    }
    return out;
}

// hash/crc32. the ieee polynomial is 0xedb88320, reflected.
inline std::uint32_t crc32_ieee(const Slice<std::uint8_t>& data) {
    static std::uint32_t table[256];
    static bool ready = false;
    if (!ready) {
        std::uint32_t i = 0;
        while (i < 256) {
            std::uint32_t c = i;
            int k = 0;
            while (k < 8) {
                c = (c & 1u) != 0 ? 0xedb88320u ^ (c >> 1) : c >> 1;
                k += 1;
            }
            table[i] = c;
            i += 1;
        }
        ready = true;
    }
    std::uint32_t crc = 0xffffffffu;
    std::size_t i = 0;
    while (i < data.len) {
        crc = table[(crc ^ data[i]) & 0xffu] ^ (crc >> 8);
        i += 1;
    }
    return crc ^ 0xffffffffu;
}

// path/filepath package, implemented as lexical path normalisation.
inline std::string filepath_clean(const std::string& path) {
    const bool absolute = !path.empty() && path[0] == '/';
    std::vector<std::string> parts;
    std::size_t start = 0;
    while (start <= path.size()) {
        const std::size_t pos = path.find('/', start);
        const std::size_t width = pos == std::string::npos
            ? std::string::npos : pos - start;
        const std::string part = path.substr(start, width);
        if (part.empty() || part == ".") {
            // empty and dot segments carry no information.
        } else if (part == "..") {
            if (!parts.empty() && parts.back() != "..") {
                parts.pop_back();
            } else if (!absolute) {
                parts.push_back(part);
            }
        } else {
            parts.push_back(part);
        }
        if (pos == std::string::npos) {
            break;
        }
        start = pos + 1;
    }
    std::string out = absolute ? "/" : "";
    std::size_t i = 0;
    while (i < parts.size()) {
        if (i > 0) {
            out += "/";
        }
        out += parts[i];
        i += 1;
    }
    if (out.empty()) {
        return ".";
    }
    return out;
}

inline std::string filepath_join(const Slice<std::string>& parts) {
    std::string joined;
    std::size_t i = 0;
    while (i < parts.len) {
        if (parts[i].empty()) {
            i += 1;
            continue;
        }
        if (joined.empty()) {
            joined = parts[i];
        } else {
            joined += "/";
            joined += parts[i];
        }
        i += 1;
    }
    if (joined.empty()) {
        return "";
    }
    return filepath_clean(joined);
}

inline std::string filepath_base(const std::string& path) {
    const std::string cleaned = filepath_clean(path);
    if (cleaned == "/") {
        return "/";
    }
    const std::size_t pos = cleaned.rfind('/');
    if (pos == std::string::npos) {
        return cleaned;
    }
    return cleaned.substr(pos + 1);
}

inline std::string filepath_dir(const std::string& path) {
    const std::string cleaned = filepath_clean(path);
    const std::size_t pos = cleaned.rfind('/');
    if (pos == std::string::npos) {
        return ".";
    }
    if (pos == 0) {
        return "/";
    }
    return cleaned.substr(0, pos);
}

inline std::string filepath_ext(const std::string& path) {
    const std::string base = filepath_base(path);
    const std::size_t pos = base.rfind('.');
    if (pos == std::string::npos) {
        return "";
    }
    return base.substr(pos);
}

inline std::tuple<std::string, std::string> filepath_split(
    const std::string& path) {
    const std::size_t pos = path.rfind('/');
    if (pos == std::string::npos) {
        return std::make_tuple(std::string(), path);
    }
    return std::make_tuple(path.substr(0, pos + 1), path.substr(pos + 1));
}

inline Slice<std::string> filepath_split_list(const std::string& path) {
    auto buf = std::make_shared<std::vector<std::string>>();
    if (!path.empty()) {
        std::size_t start = 0;
        while (true) {
            const std::size_t pos = path.find(':', start);
            if (pos == std::string::npos) {
                buf->push_back(path.substr(start));
                break;
            }
            buf->push_back(path.substr(start, pos - start));
            start = pos + 1;
        }
    }
    return Slice<std::string>(buf, 0, buf->size(), buf->size());
}

inline std::tuple<std::string, Error> filepath_abs(const std::string& path) {
    if (!path.empty() && path[0] == '/') {
        return std::make_tuple(filepath_clean(path), Error{});
    }
    std::tuple<std::string, Error> wd = os_getwd();
    if (!std::get<1>(wd).is_nil()) {
        return std::make_tuple(std::string(), std::get<1>(wd));
    }
    if (path.empty()) {
        return std::make_tuple(std::get<0>(wd), Error{});
    }
    return std::make_tuple(filepath_clean(std::get<0>(wd) + "/" + path),
                           Error{});
}

// path package uses the same slash-only lexer as filepath on the host platform.
inline std::string path_clean(const std::string& p) { return filepath_clean(p); }
inline std::string path_base(const std::string& p) { return filepath_base(p); }
inline std::string path_dir(const std::string& p) { return filepath_dir(p); }
inline std::string path_ext(const std::string& p) { return filepath_ext(p); }

inline std::string path_join(const Slice<std::string>& parts) {
    return filepath_join(parts);
}

// unicode/utf8 package, built on the core rune decoder.
inline std::int64_t utf8_rune_count_in_string(const std::string& s) {
    std::size_t i = 0;
    std::int64_t total = 0;
    while (i < s.size()) {
        std::int64_t cp = 0;
        const std::size_t width = decode_rune(s, i, cp);
        i += width == 0 ? 1 : width;
        total += 1;
    }
    return total;
}

inline bool utf8_valid_string(const std::string& s) {
    std::size_t i = 0;
    while (i < s.size()) {
        std::int64_t cp = 0;
        const std::size_t width = decode_rune(s, i, cp);
        if (width == 0) {
            return false;
        }
        i += width;
    }
    return true;
}

inline std::int64_t utf8_rune_len(std::int64_t r) {
    if (r < 0 || r > 0x10ffff
        || (r >= 0xd800 && r <= 0xdfff)) {
        return -1;
    }
    if (r < 0x80) {
        return 1;
    }
    if (r < 0x800) {
        return 2;
    }
    if (r < 0x10000) {
        return 3;
    }
    return 4;
}

// math/bits package. the operations stay explicit so they do not depend on
// compiler intrinsics that differ between c++17 toolchains.
inline int bits_ones_count64(std::uint64_t x) {
    int total = 0;
    while (x != 0) {
        x &= x - 1;
        total += 1;
    }
    return total;
}

inline int bits_len64(std::uint64_t x) {
    int total = 0;
    while (x != 0) {
        x >>= 1;
        total += 1;
    }
    return total;
}

inline int bits_trailing_zeros64(std::uint64_t x) {
    if (x == 0) {
        return 64;
    }
    int total = 0;
    while ((x & 1) == 0) {
        x >>= 1;
        total += 1;
    }
    return total;
}

inline int bits_leading_zeros64(std::uint64_t x) {
    return 64 - bits_len64(x);
}

// strconv formatters used by generated code. go prints digits in lower case
// for bases above ten, which matches the table below.
inline std::string strconv_format_bool(bool value) {
    return value ? "true" : "false";
}

inline std::string strconv_format_int(std::int64_t value, std::int64_t base) {
    if (value == 0) {
        return "0";
    }
    if (base < 2 || base > 36) {
        panic("strconv: invalid base");
    }
    const char* digits = "0123456789abcdefghijklmnopqrstuvwxyz";
    std::uint64_t rest = value < 0
        ? static_cast<std::uint64_t>(-(value + 1)) + 1
        : static_cast<std::uint64_t>(value);
    std::string out;
    while (rest != 0) {
        out.insert(out.begin(), digits[rest % static_cast<std::uint64_t>(base)]);
        rest /= static_cast<std::uint64_t>(base);
    }
    if (value < 0) {
        out.insert(out.begin(), '-');
    }
    return out;
}

inline std::string strconv_format_uint(std::uint64_t value, std::int64_t base) {
    if (value == 0) {
        return "0";
    }
    if (base < 2 || base > 36) {
        panic("strconv: invalid base");
    }
    const char* digits = "0123456789abcdefghijklmnopqrstuvwxyz";
    std::string out;
    while (value != 0) {
        out.insert(out.begin(),
                   digits[value % static_cast<std::uint64_t>(base)]);
        value /= static_cast<std::uint64_t>(base);
    }
    return out;
}

// shared integer parser for strconv.ParseInt and ParseUint. base 0 infers the
// base from a prefix: 0x, 0b, 0o, or a bare leading zero for octal. underscores
// are accepted between digits only in that inferred mode, as go allows.
inline std::tuple<std::uint64_t, Error> strconv_parse_uint(
    const std::string& s, std::int64_t base, std::uint64_t limit,
    const std::string& fn) {
    const auto invalid = [&]() {
        return std::make_tuple(std::uint64_t{0}, new_error(
            fn + ": parsing " + quote_bytes(s) + ": invalid syntax"));
    };
    if (s.empty()) {
        return invalid();
    }
    std::int64_t radix = base;
    std::size_t i = 0;
    if (radix == 0) {
        if (s.size() >= 2 && s[0] == '0') {
            const char c = s[1];
            if (c == 'x' || c == 'X') {
                radix = 16;
                i = 2;
            } else if (c == 'b' || c == 'B') {
                radix = 2;
                i = 2;
            } else if (c == 'o' || c == 'O') {
                radix = 8;
                i = 2;
            } else {
                radix = 8;
                i = 1;
            }
        } else {
            radix = 10;
        }
    }
    if (radix < 2 || radix > 36) {
        return invalid();
    }
    std::uint64_t value = 0;
    bool any = false;
    bool overflow = false;
    bool underscore = false;
    while (i < s.size()) {
        const char c = s[i];
        if (c == '_') {
            if (base != 0 || !any || underscore) {
                return invalid();
            }
            underscore = true;
            i += 1;
            continue;
        }
        std::int64_t digit = 0;
        if (c >= '0' && c <= '9') {
            digit = c - '0';
        } else if (c >= 'a' && c <= 'z') {
            digit = c - 'a' + 10;
        } else if (c >= 'A' && c <= 'Z') {
            digit = c - 'A' + 10;
        } else {
            return invalid();
        }
        if (digit >= radix) {
            return invalid();
        }
        any = true;
        underscore = false;
        const std::uint64_t d = static_cast<std::uint64_t>(digit);
        if (!overflow) {
            if (value > (limit - d) / static_cast<std::uint64_t>(radix)) {
                overflow = true;
            } else {
                value = value * static_cast<std::uint64_t>(radix) + d;
            }
        }
        i += 1;
    }
    if (!any || underscore) {
        return invalid();
    }
    if (overflow) {
        return std::make_tuple(limit, new_error(
            fn + ": parsing " + quote_bytes(s) + ": value out of range"));
    }
    return std::make_tuple(value, Error{});
}

inline std::tuple<std::int64_t, Error> strconv_parse_int(
    const std::string& s, std::int64_t base, std::int64_t bit_size) {
    const auto invalid = [&]() {
        return std::make_tuple(std::int64_t{0}, new_error(
            "strconv.ParseInt: parsing " + quote_bytes(s) + ": invalid syntax"));
    };
    if (s.empty()) {
        return invalid();
    }
    bool neg = false;
    std::size_t start = 0;
    if (s[0] == '+' || s[0] == '-') {
        neg = s[0] == '-';
        start = 1;
    }
    if (start == s.size()) {
        return invalid();
    }
    std::int64_t bits = bit_size == 0 ? 64 : bit_size;
    if (bits != 8 && bits != 16 && bits != 32 && bits != 64) {
        return std::make_tuple(std::int64_t{0}, new_error(
            "strconv.ParseInt: invalid bit size " + strconv_format_int(bit_size, 10)));
    }
    const std::uint64_t positive =
        (std::uint64_t{1} << static_cast<unsigned>(bits - 1)) - 1u;
    const std::uint64_t limit = neg ? positive + 1u : positive;
    auto parsed = strconv_parse_uint(s.substr(start), base, limit,
                                     "strconv.ParseInt");
    if (!std::get<1>(parsed).is_nil()) {
        return std::make_tuple(std::int64_t{0}, std::get<1>(parsed));
    }
    const std::uint64_t magnitude = std::get<0>(parsed);
    if (neg) {
        if (magnitude == (std::uint64_t{1} << 63)) {
            return std::make_tuple(std::numeric_limits<std::int64_t>::min(),
                                   Error{});
        }
        return std::make_tuple(-static_cast<std::int64_t>(magnitude), Error{});
    }
    return std::make_tuple(static_cast<std::int64_t>(magnitude), Error{});
}

inline std::tuple<std::uint64_t, Error> strconv_parse_uint_call(
    const std::string& s, std::int64_t base, std::int64_t bit_size) {
    const auto invalid = [&]() {
        return std::make_tuple(std::uint64_t{0}, new_error(
            "strconv.ParseUint: parsing " + quote_bytes(s) + ": invalid syntax"));
    };
    if (s.empty()) {
        return invalid();
    }
    if (s[0] == '+' || s[0] == '-') {
        return invalid();
    }
    std::int64_t bits = bit_size == 0 ? 64 : bit_size;
    if (bits != 8 && bits != 16 && bits != 32 && bits != 64) {
        return std::make_tuple(std::uint64_t{0}, new_error(
            "strconv.ParseUint: invalid bit size " + strconv_format_int(bit_size, 10)));
    }
    const std::uint64_t limit =
        (std::uint64_t{1} << static_cast<unsigned>(bits)) - 1u;
    return strconv_parse_uint(s, base, limit, "strconv.ParseUint");
}

inline std::tuple<bool, Error> strconv_parse_bool(const std::string& s) {
    if (s == "1" || s == "t" || s == "T" || s == "true" || s == "TRUE"
        || s == "True") {
        return std::make_tuple(true, Error{});
    }
    if (s == "0" || s == "f" || s == "F" || s == "false" || s == "FALSE"
        || s == "False") {
        return std::make_tuple(false, Error{});
    }
    return std::make_tuple(false, new_error(
        "strconv.ParseBool: parsing " + quote_bytes(s) + ": invalid syntax"));
}

inline std::tuple<double, Error> strconv_parse_float(const std::string& s,
                                                     std::int64_t bit_size) {
    if (s.empty()) {
        return std::make_tuple(0.0, new_error(
            "strconv.ParseFloat: parsing " + quote_bytes(s)
            + ": invalid syntax"));
    }
    const char* begin = s.c_str();
    char* end = nullptr;
    const double value = std::strtod(begin, &end);
    if (end != begin + s.size()) {
        return std::make_tuple(0.0, new_error(
            "strconv.ParseFloat: parsing " + quote_bytes(s)
            + ": invalid syntax"));
    }
    if (bit_size == 32) {
        return std::make_tuple(static_cast<double>(static_cast<float>(value)),
                               Error{});
    }
    return std::make_tuple(value, Error{});
}

// sort package. only the active window of a slice is sorted, so slice views
// keep their offset and share the same backing storage after sorting.
inline void sort_ints(const Slice<std::int64_t>& v) {
    if (v.buf == nullptr || v.len == 0) {
        return;
    }
    std::int64_t* first = v.buf->data() + v.off;
    std::sort(first, first + v.len);
}

inline void sort_strings(const Slice<std::string>& v) {
    if (v.buf == nullptr || v.len == 0) {
        return;
    }
    std::string* first = v.buf->data() + v.off;
    std::sort(first, first + v.len);
}

inline void sort_float64s(const Slice<double>& v) {
    if (v.buf == nullptr || v.len == 0) {
        return;
    }
    double* first = v.buf->data() + v.off;
    std::sort(first, first + v.len);
}

inline std::int64_t sort_search_ints(const Slice<std::int64_t>& v,
                                     std::int64_t value) {
    if (v.buf == nullptr || v.len == 0) {
        return 0;
    }
    const std::int64_t* first = v.buf->data() + v.off;
    const std::int64_t* last = first + v.len;
    const std::int64_t* at = std::lower_bound(first, last, value);
    return static_cast<std::int64_t>(at - first);
}

inline bool sort_ints_are_sorted(const Slice<std::int64_t>& v) {
    if (v.buf == nullptr || v.len <= 1) {
        return true;
    }
    std::size_t i = v.off + 1;
    const std::size_t end = v.off + v.len;
    while (i < end) {
        if ((*v.buf)[i] < (*v.buf)[i - 1]) {
            return false;
        }
        i += 1;
    }
    return true;
}

inline bool sort_strings_are_sorted(const Slice<std::string>& v) {
    if (v.buf == nullptr || v.len <= 1) {
        return true;
    }
    std::size_t i = v.off + 1;
    const std::size_t end = v.off + v.len;
    while (i < end) {
        if ((*v.buf)[i] < (*v.buf)[i - 1]) {
            return false;
        }
        i += 1;
    }
    return true;
}

inline bool sort_float64s_are_sorted(const Slice<double>& v) {
    if (v.buf == nullptr || v.len <= 1) {
        return true;
    }
    std::size_t i = v.off + 1;
    const std::size_t end = v.off + v.len;
    while (i < end) {
        if ((*v.buf)[i] < (*v.buf)[i - 1]) {
            return false;
        }
        i += 1;
    }
    return true;
}

inline std::int64_t sort_search_strings(const Slice<std::string>& v,
                                        const std::string& value) {
    if (v.buf == nullptr || v.len == 0) {
        return 0;
    }
    const std::string* first = v.buf->data() + v.off;
    const std::string* last = first + v.len;
    const std::string* at = std::lower_bound(first, last, value);
    return static_cast<std::int64_t>(at - first);
}

inline std::int64_t sort_search_float64s(const Slice<double>& v,
                                         double value) {
    if (v.buf == nullptr || v.len == 0) {
        return 0;
    }
    const double* first = v.buf->data() + v.off;
    const double* last = first + v.len;
    const double* at = std::lower_bound(first, last, value);
    return static_cast<std::int64_t>(at - first);
}

// sort.Slice and sort.SliceStable take a less function over indices. sorting an
// index permutation instead of the elements keeps the less callback reading the
// original positions, which is what go's contract assumes, and it avoids
// deriving indices from element addresses that a sort may move.
template <typename T>
inline void sort_slice_impl(const Slice<T>& v,
                            const std::function<bool(std::int64_t,
                                                     std::int64_t)>& less,
                            bool stable) {
    if (v.buf == nullptr || v.len <= 1) {
        return;
    }
    const std::size_t n = static_cast<std::size_t>(v.len);
    std::vector<std::size_t> order(n);
    std::size_t i = 0;
    while (i < n) {
        order[i] = i;
        i += 1;
    }
    const auto cmp = [&less](std::size_t a, std::size_t b) {
        return less(static_cast<std::int64_t>(a), static_cast<std::int64_t>(b));
    };
    if (stable) {
        std::stable_sort(order.begin(), order.end(), cmp);
    } else {
        std::sort(order.begin(), order.end(), cmp);
    }
    std::vector<T> moved;
    moved.reserve(n);
    i = 0;
    while (i < n) {
        moved.push_back(v[order[i]]);
        i += 1;
    }
    i = 0;
    while (i < n) {
        v[i] = std::move(moved[i]);
        i += 1;
    }
}

template <typename T>
inline void sort_slice(const Slice<T>& v,
                       const std::function<bool(std::int64_t,
                                                std::int64_t)>& less) {
    sort_slice_impl(v, less, false);
}

template <typename T>
inline void sort_slice_stable(const Slice<T>& v,
                              const std::function<bool(std::int64_t,
                                                       std::int64_t)>& less) {
    sort_slice_impl(v, less, true);
}

template <typename T>
inline bool sort_slice_is_sorted(
    const Slice<T>& v,
    const std::function<bool(std::int64_t, std::int64_t)>& less) {
    std::int64_t i = 1;
    while (i < static_cast<std::int64_t>(v.len)) {
        if (less(i, i - 1)) {
            return false;
        }
        i += 1;
    }
    return true;
}

// sort.Search returns the smallest index in [0, n) where the predicate turns
// true, or n when it never does.
inline std::int64_t sort_search(
    std::int64_t n, const std::function<bool(std::int64_t)>& pred) {
    std::int64_t lo = 0;
    std::int64_t hi = n;
    while (lo < hi) {
        const std::int64_t mid = lo + (hi - lo) / 2;
        if (pred(mid)) {
            hi = mid;
        } else {
            lo = mid + 1;
        }
    }
    return lo;
}

// math/rand package. a single inline engine keeps header-only builds from
// creating one generator per translation unit.
inline std::mt19937_64& rand_engine() {
    static std::mt19937_64 engine(1);
    return engine;
}

inline void rand_seed(std::int64_t seed) {
    rand_engine().seed(static_cast<std::uint64_t>(seed));
}

inline std::int64_t rand_intn(std::int64_t n) {
    if (n <= 0) {
        panic("invalid argument to Intn");
    }
    std::uniform_int_distribution<std::int64_t> dist(0, n - 1);
    return dist(rand_engine());
}

inline std::int64_t rand_int() {
    std::uniform_int_distribution<std::int64_t> dist(
        0, std::numeric_limits<std::int64_t>::max());
    return dist(rand_engine());
}

inline double rand_float64() {
    std::uniform_real_distribution<double> dist(0.0, 1.0);
    return dist(rand_engine());
}

// rand.Perm returns a pseudo-random permutation of 0..n-1, built with the same
// inside-out swap loop the go source uses.
inline Slice<std::int64_t> rand_perm(std::int64_t n) {
    auto buf = std::make_shared<std::vector<std::int64_t>>(
        static_cast<std::size_t>(n < 0 ? 0 : n));
    std::int64_t i = 0;
    while (i < n) {
        (*buf)[static_cast<std::size_t>(i)] = i;
        i += 1;
    }
    i = n - 1;
    while (i > 0) {
        const std::int64_t j = rand_intn(i + 1);
        std::swap((*buf)[static_cast<std::size_t>(i)],
                  (*buf)[static_cast<std::size_t>(j)]);
        i -= 1;
    }
    const std::size_t len = buf->size();
    return Slice<std::int64_t>(buf, 0, len, len);
}

// rand.Shuffle runs the caller's swap function for each step of a Fisher-Yates
// shuffle, so the observable swap sequence is what go would produce for the
// same random source.
inline void rand_shuffle(
    std::int64_t n,
    const std::function<void(std::int64_t, std::int64_t)>& swap) {
    std::int64_t i = n - 1;
    while (i > 0) {
        const std::int64_t j = rand_intn(i + 1);
        swap(i, j);
        i -= 1;
    }
}

} // namespace gocpp
