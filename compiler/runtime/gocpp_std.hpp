// standard library bridge for c++ emitted by the go to c++ compiler.
//
// this header is included at the end of gocpp.hpp, after the core slice and
// printing layers exist. each helper maps one go package call to a small piece
// of the c++17 standard library, so generated code never has to name a c++
// container or algorithm directly. adding a helper here is the supported way
// to widen the go surface without changing emitted spelling.

#pragma once

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <limits>
#include <memory>
#include <random>
#include <sstream>
#include <string>
#include <tuple>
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

} // namespace gocpp
