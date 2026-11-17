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
template <typename K, typename V>
struct Map {
    std::unordered_map<K, V> data;

    Map() = default;

    Map(std::initializer_list<std::pair<K, V>> xs) {
        for (const auto& item : xs) {
            data.insert(item);
        }
    }
};

template <typename K, typename V>
inline Map<K, V> map_lit(std::initializer_list<std::pair<K, V>> xs) {
    return Map<K, V>(xs);
}

template <typename K, typename V>
inline std::int64_t map_len(const Map<K, V>& m) {
    return static_cast<std::int64_t>(m.data.size());
}

template <typename K, typename V>
inline std::int64_t len(const Map<K, V>& m) {
    return map_len(m);
}

template <typename K, typename V>
inline bool map_has(const Map<K, V>& m,
                    const typename type_identity<K>::type& key) {
    return m.data.find(key) != m.data.end();
}

template <typename K, typename V>
inline V map_get(const Map<K, V>& m,
                 const typename type_identity<K>::type& key) {
    const auto it = m.data.find(key);
    if (it == m.data.end()) {
        return V{};
    }
    return it->second;
}

template <typename K, typename V>
inline void map_set(Map<K, V>& m,
                    const typename type_identity<K>::type& key,
                    const typename type_identity<V>::type& value) {
    m.data[key] = value;
}

template <typename K, typename V>
inline void map_delete(Map<K, V>& m,
                       const typename type_identity<K>::type& key) {
    m.data.erase(key);
}

// fmt prints map keys in sorted order. keeping that rule in the writer means
// differential tests never depend on hash layout.
template <typename K, typename V>
inline void write_value(std::ostream& out, const Map<K, V>& m) {
    std::vector<const K*> keys;
    keys.reserve(m.data.size());
    for (const auto& item : m.data) {
        keys.push_back(&item.first);
    }
    std::sort(keys.begin(), keys.end(),
              [](const K* a, const K* b) { return *a < *b; });
    out << "map[";
    bool first = true;
    for (const K* key : keys) {
        if (!first) {
            out << ' ';
        }
        first = false;
        write_value(out, *key);
        out << ':';
        write_value(out, m.data.at(*key));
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
