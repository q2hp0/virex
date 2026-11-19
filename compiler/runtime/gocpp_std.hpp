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
#include <climits>
#include <csignal>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <dirent.h>
#include <fcntl.h>
#include <functional>
#include <limits>
#include <memory>
#include <mutex>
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

#if defined(__linux__)
#include <sys/random.h>
#include <sys/syscall.h>
#include <linux/close_range.h>
#endif

// the process environment, synchronized for concurrent readers and writers.
extern char** environ;

namespace gocpp {

// process-wide lock for all environment access in the runtime headers and
// native helpers that share this mechanism. recursive so callers may compose
// helpers safely.
inline std::recursive_mutex& os_env_mutex() {
    static std::recursive_mutex m;
    return m;
}

inline std::string os_getenv_locked(const char* key) {
    std::lock_guard<std::recursive_mutex> lock(os_env_mutex());
    const char* value = std::getenv(key);
    return value != nullptr ? std::string(value) : std::string();
}

inline std::string os_getenv_locked(const std::string& key) {
    return os_getenv_locked(key.c_str());
}

// close every file descriptor >= low, preserving except_fd when it is >= low.
// used in child processes between fork and exec, so it avoids allocation and
// non-async-signal-safe library calls as much as the platform allows.
inline void os_closefrom_except(int low, int except_fd) {
    if (low < 0) {
        low = 0;
    }
#if defined(__linux__)
    auto try_close_range = [](unsigned int first, unsigned int last) {
        if (first > last) {
            return;
        }
#if defined(__NR_close_range)
        (void)::syscall(__NR_close_range, first, last, 0u);
#else
        (void)first;
        (void)last;
#endif
    };
    const unsigned int lo = static_cast<unsigned int>(low);
    if (except_fd < low) {
        try_close_range(lo, ~0u);
    } else {
        const unsigned int ex = static_cast<unsigned int>(except_fd);
        if (ex > lo) {
            try_close_range(lo, ex - 1u);
        }
        if (ex < ~0u) {
            try_close_range(ex + 1u, ~0u);
        }
    }
#endif
    for (int fd = low; fd < 65536; ++fd) {
        if (fd == except_fd) {
            continue;
        }
        (void)::close(fd);
    }
}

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

    using key_type = K;
    using mapped_type = V;
    using value_type = V;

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
inline void clear(Map<K, V>& m) {
    map_clear(m);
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
inline void map_clear(Map<K, V>& m) {
    if (m.data) {
        m.data->clear();
    }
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
    if (s.size() > std::numeric_limits<std::size_t>::max() / n) {
        panic("strings: Repeat count causes overflow");
    }
    const std::size_t total = s.size() * n;
    if (total > out.max_size()) {
        panic("strings: Repeat count causes overflow");
    }
    out.reserve(total);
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

// isSeparator mirrors the rule strings.Title uses for ascii: letters, digits,
// and underscore keep a word going; anything else starts a new one.
inline bool strings_is_separator(std::int32_t r) {
    if (r <= 0x7f) {
        if ((r >= '0' && r <= '9') || (r >= 'a' && r <= 'z')
            || (r >= 'A' && r <= 'Z') || r == '_') {
            return false;
        }
        return true;
    }
    // latin-1 letters are word characters; whitespace separates.
    if (r >= 0x00c0 && r <= 0x00ff && r != 0x00d7 && r != 0x00f7) {
        return false;
    }
    return r == 0x0085 || r == 0x00a0 || r == ' ' || r == '\t'
        || r == '\n' || r == '\r' || r == '\v' || r == '\f';
}

inline std::string strings_title(const std::string& s) {
    std::string out;
    std::int32_t prev = ' ';
    std::size_t at = 0;
    while (at < s.size()) {
        std::int64_t cp = 0;
        std::size_t w = decode_rune(s, at, cp);
        if (w == 0) {
            cp = 0xfffd;
            w = 1;
        }
        std::int32_t rune = static_cast<std::int32_t>(cp);
        if (strings_is_separator(prev) && rune >= 'a' && rune <= 'z') {
            rune -= 32;
        }
        prev = static_cast<std::int32_t>(cp);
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
    if (once.size() > std::numeric_limits<std::size_t>::max() / n) {
        panic("bytes: Repeat count causes overflow");
    }
    const std::size_t total = once.size() * n;
    if (total > out.max_size()) {
        panic("bytes: Repeat count causes overflow");
    }
    out.reserve(total);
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
    return new_sys_error(op + " " + path + ": " + os_reason(code), code);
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
    const int fd = ::open(name.c_str(),
                          O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC,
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
    std::lock_guard<std::recursive_mutex> lock(os_env_mutex());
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
    std::lock_guard<std::recursive_mutex> lock(os_env_mutex());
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
    std::lock_guard<std::recursive_mutex> lock(os_env_mutex());
    if (::setenv(key.c_str(), value.c_str(), 1) != 0) {
        const int code = errno;
        return os_error("setenv", key, code);
    }
    return Error{};
}

inline Error os_unsetenv(const std::string& key) {
    if (key.empty() || key.find('=') != std::string::npos
        || key.find('\0') != std::string::npos) {
        return new_error("unsetenv: invalid argument");
    }
    std::lock_guard<std::recursive_mutex> lock(os_env_mutex());
    if (::unsetenv(key.c_str()) != 0) {
        const int code = errno;
        return os_error("unsetenv", key, code);
    }
    return Error{};
}

inline Slice<std::string> os_environ() {
    auto buf = std::make_shared<std::vector<std::string>>();
    std::lock_guard<std::recursive_mutex> lock(os_env_mutex());
    char** entry = ::environ;
    while (entry != nullptr && *entry != nullptr) {
        buf->push_back(std::string(*entry));
        entry += 1;
    }
    return Slice<std::string>(buf, 0, buf->size(), buf->size());
}

// time package. durations are nanoseconds, the same unit go stores in a
// time.Duration.
inline void time_sleep(std::int64_t ns) {
    if (ns > 0) {
        std::this_thread::sleep_for(std::chrono::nanoseconds(ns));
    }
}

// time.Month and time.Weekday are integer types with a String method. the
// wrapper keeps the name available to fmt while == still compares the value.
struct GoMonth {
    int v = 1;
};

inline bool operator==(GoMonth a, GoMonth b) { return a.v == b.v; }

inline bool operator!=(GoMonth a, GoMonth b) { return a.v != b.v; }

inline std::string time_month_string(GoMonth m) {
    static const char* names[12] = { "January", "February", "March", "April",
        "May", "June", "July", "August", "September", "October", "November",
        "December" };
    if (m.v >= 1 && m.v <= 12) {
        return names[m.v - 1];
    }
    return "Month(" + std::to_string(m.v) + ")";
}

inline std::string virex_go_string(const GoMonth& m) {
    return time_month_string(m);
}

inline std::ostream& operator<<(std::ostream& out, const GoMonth& m) {
    out << time_month_string(m);
    return out;
}

struct GoWeekday {
    int v = 0;
};

inline bool operator==(GoWeekday a, GoWeekday b) { return a.v == b.v; }

inline bool operator!=(GoWeekday a, GoWeekday b) { return a.v != b.v; }

inline std::string time_weekday_string(GoWeekday w) {
    static const char* names[7] = { "Sunday", "Monday", "Tuesday",
        "Wednesday", "Thursday", "Friday", "Saturday" };
    if (w.v >= 0 && w.v <= 6) {
        return names[w.v];
    }
    return "Weekday(" + std::to_string(w.v) + ")";
}

inline std::string virex_go_string(const GoWeekday& w) {
    return time_weekday_string(w);
}

inline std::ostream& operator<<(std::ostream& out, const GoWeekday& w) {
    out << time_weekday_string(w);
    return out;
}

// 0001-01-01T00:00:00Z, the go zero time. keeping the offset lets Add, Sub,
// and formatting treat the zero value as a real instant instead of 1970.
inline constexpr std::int64_t time_zero_unix = -62135596800LL;

struct GoTime {
    std::int64_t sec = 0;
    std::int64_t nsec = 0;
    bool local = true;
    bool zero = true;
};

inline bool operator==(const GoTime& a, const GoTime& b) {
    if (a.zero || b.zero) {
        return a.zero && b.zero;
    }
    return a.sec == b.sec && a.nsec == b.nsec;
}

inline bool operator!=(const GoTime& a, const GoTime& b) {
    return !(a == b);
}

inline void time_normalize(std::int64_t& sec, std::int64_t& nsec) {
    std::int64_t carry = nsec / 1000000000LL;
    nsec %= 1000000000LL;
    if (nsec < 0) {
        nsec += 1000000000LL;
        carry -= 1;
    }
    sec += carry;
}

inline GoTime time_make(std::int64_t sec, std::int64_t nsec, bool local) {
    GoTime t;
    time_normalize(sec, nsec);
    t.sec = sec;
    t.nsec = nsec;
    t.local = local;
    t.zero = false;
    return t;
}

inline GoTime time_now() {
    const auto now = std::chrono::system_clock::now().time_since_epoch();
    const auto secs = std::chrono::duration_cast<std::chrono::seconds>(now);
    const auto nanos =
        std::chrono::duration_cast<std::chrono::nanoseconds>(now - secs);
    return time_make(static_cast<std::int64_t>(secs.count()),
                     static_cast<std::int64_t>(nanos.count()), true);
}

inline GoTime time_unix(std::int64_t sec, std::int64_t nsec) {
    return time_make(sec, nsec, true);
}

inline GoTime time_unix_milli(std::int64_t ms) {
    std::int64_t sec = ms / 1000;
    std::int64_t rem = ms % 1000;
    if (rem < 0) {
        rem += 1000;
        sec -= 1;
    }
    return time_make(sec, rem * 1000000LL, true);
}

inline GoTime time_unix_micro(std::int64_t us) {
    std::int64_t sec = us / 1000000;
    std::int64_t rem = us % 1000000;
    if (rem < 0) {
        rem += 1000000;
        sec -= 1;
    }
    return time_make(sec, rem * 1000LL, true);
}

inline bool time_is_zero(const GoTime& t) { return t.zero; }

inline std::int64_t time_unix_seconds(const GoTime& t) {
    return t.zero ? time_zero_unix : t.sec;
}

inline std::int64_t time_saturate(__int128 value) {
    const __int128 hi = static_cast<__int128>(
        std::numeric_limits<std::int64_t>::max());
    const __int128 lo = static_cast<__int128>(
        std::numeric_limits<std::int64_t>::min());
    if (value > hi) {
        return std::numeric_limits<std::int64_t>::max();
    }
    if (value < lo) {
        return std::numeric_limits<std::int64_t>::min();
    }
    return static_cast<std::int64_t>(value);
}

inline std::int64_t time_unix_nano(const GoTime& t) {
    const std::int64_t sec = t.zero ? time_zero_unix : t.sec;
    const std::int64_t nsec = t.zero ? 0 : t.nsec;
    return time_saturate(static_cast<__int128>(sec) * 1000000000LL + nsec);
}

inline std::int64_t time_unix_milli_value(const GoTime& t) {
    const std::int64_t sec = t.zero ? time_zero_unix : t.sec;
    const std::int64_t nsec = t.zero ? 0 : t.nsec;
    return time_saturate(static_cast<__int128>(sec) * 1000LL
                         + nsec / 1000000LL);
}

inline std::int64_t time_unix_micro_value(const GoTime& t) {
    const std::int64_t sec = t.zero ? time_zero_unix : t.sec;
    const std::int64_t nsec = t.zero ? 0 : t.nsec;
    return time_saturate(static_cast<__int128>(sec) * 1000000LL
                         + nsec / 1000LL);
}

inline GoTime time_add(const GoTime& t, std::int64_t d) {
    const std::int64_t sec = t.zero ? time_zero_unix : t.sec;
    const std::int64_t nsec = t.zero ? 0 : t.nsec;
    const std::int64_t total = time_saturate(
        static_cast<__int128>(sec) * 1000000000LL + nsec + d);
    std::int64_t out_sec = total / 1000000000LL;
    std::int64_t out_nsec = total % 1000000000LL;
    if (out_nsec < 0) {
        out_nsec += 1000000000LL;
        out_sec -= 1;
    }
    return time_make(out_sec, out_nsec, t.local);
}

inline std::int64_t time_sub(const GoTime& a, const GoTime& b) {
    const std::int64_t asec = a.zero ? time_zero_unix : a.sec;
    const std::int64_t ansec = a.zero ? 0 : a.nsec;
    const std::int64_t bsec = b.zero ? time_zero_unix : b.sec;
    const std::int64_t bnsec = b.zero ? 0 : b.nsec;
    return time_saturate(static_cast<__int128>(asec - bsec) * 1000000000LL
                         + (ansec - bnsec));
}

inline int time_compare(const GoTime& a, const GoTime& b) {
    const std::int64_t asec = a.zero ? time_zero_unix : a.sec;
    const std::int64_t bsec = b.zero ? time_zero_unix : b.sec;
    if (asec != bsec) {
        return asec < bsec ? -1 : 1;
    }
    const std::int64_t ansec = a.zero ? 0 : a.nsec;
    const std::int64_t bnsec = b.zero ? 0 : b.nsec;
    if (ansec != bnsec) {
        return ansec < bnsec ? -1 : 1;
    }
    return 0;
}

inline bool time_before(const GoTime& a, const GoTime& b) {
    return time_compare(a, b) < 0;
}

inline bool time_after(const GoTime& a, const GoTime& b) {
    return time_compare(a, b) > 0;
}

inline bool time_equal(const GoTime& a, const GoTime& b) {
    return time_compare(a, b) == 0;
}

inline GoTime time_utc(const GoTime& t) {
    GoTime out = t;
    out.local = false;
    return out;
}

inline GoTime time_local(const GoTime& t) {
    GoTime out = t;
    out.local = true;
    return out;
}

// nanoseconds since the zero time (year 1) need 128 bits: the span from year
// 1 to a modern instant already exceeds the int64 nanosecond range.
inline __int128 time_abs_wide(const GoTime& t) {
    const std::int64_t sec = t.zero ? time_zero_unix : t.sec;
    const std::int64_t nsec = t.zero ? 0 : t.nsec;
    return (static_cast<__int128>(sec) - time_zero_unix) * 1000000000LL
        + nsec;
}

inline GoTime time_from_abs_wide(__int128 abs, bool local) {
    __int128 sec = abs / 1000000000LL;
    __int128 nsec = abs % 1000000000LL;
    if (nsec < 0) {
        nsec += 1000000000LL;
        sec -= 1;
    }
    return time_make(time_zero_unix + static_cast<std::int64_t>(sec),
                     static_cast<std::int64_t>(nsec), local);
}

inline GoTime time_truncate(const GoTime& t, std::int64_t d) {
    if (d <= 0) {
        return t;
    }
    const __int128 abs = time_abs_wide(t);
    __int128 r = abs % d;
    if (r < 0) {
        r += d;
    }
    return time_from_abs_wide(abs - r, t.local);
}

inline GoTime time_round(const GoTime& t, std::int64_t d) {
    if (d <= 0) {
        return t;
    }
    const __int128 abs = time_abs_wide(t);
    __int128 r = abs % d;
    if (r < 0) {
        r += d;
    }
    __int128 out = abs - r;
    if (r + r >= d) {
        out += d;
    }
    return time_from_abs_wide(out, t.local);
}

inline std::int64_t time_since(const GoTime& t) {
    return time_sub(time_now(), t);
}

inline std::int64_t time_until(const GoTime& t) {
    return time_sub(t, time_now());
}

// method spellings. the package constructors take integers, so these one
// argument overloads stay unambiguous.
inline std::int64_t time_unix(const GoTime& t) {
    return time_unix_seconds(t);
}

inline std::int64_t time_unix_milli(const GoTime& t) {
    return time_unix_milli_value(t);
}

inline std::int64_t time_unix_micro(const GoTime& t) {
    return time_unix_micro_value(t);
}

// time.Location is only ever UTC or Local in this runtime. the wrapper keeps
// time.Date's last argument typed while still comparing with ==.
struct GoLocation {
    bool local = false;
};

inline bool operator==(GoLocation a, GoLocation b) {
    return a.local == b.local;
}

inline bool operator!=(GoLocation a, GoLocation b) {
    return a.local != b.local;
}

inline std::string time_location_string(GoLocation l) {
    return l.local ? "Local" : "UTC";
}

inline std::string virex_go_string(const GoLocation& l) {
    return time_location_string(l);
}

inline std::ostream& operator<<(std::ostream& out, const GoLocation& l) {
    out << time_location_string(l);
    return out;
}

inline GoTime time_date_value(std::int64_t year, std::int64_t month,
                              std::int64_t day, std::int64_t hour,
                              std::int64_t minute, std::int64_t second,
                              std::int64_t nsec, GoLocation loc) {
    std::tm tm{};
    tm.tm_year = static_cast<int>(year) - 1900;
    tm.tm_mon = static_cast<int>(month) - 1;
    tm.tm_mday = static_cast<int>(day);
    tm.tm_hour = static_cast<int>(hour);
    tm.tm_min = static_cast<int>(minute);
    tm.tm_sec = static_cast<int>(second);
    tm.tm_isdst = -1;
    std::time_t tt = 0;
    if (loc.local) {
        tt = ::mktime(&tm);
    } else {
        tt = ::timegm(&tm);
    }
    return time_make(static_cast<std::int64_t>(tt), nsec, loc.local);
}

inline GoTime time_date_value(std::int64_t year, GoMonth month,
                              std::int64_t day, std::int64_t hour,
                              std::int64_t minute, std::int64_t second,
                              std::int64_t nsec, GoLocation loc) {
    return time_date_value(year, month.v, day, hour, minute, second, nsec,
                           loc);
}

struct GoCivil {
    int year = 1;
    int month = 1;
    int day = 1;
    int hour = 0;
    int minute = 0;
    int second = 0;
    int wday = 0;
    int yday = 1;
    long offset = 0;
    std::string zone = "UTC";
};

inline GoCivil time_civil(const GoTime& t) {
    GoCivil c;
    if (t.zero) {
        return c;
    }
    const std::time_t tt = static_cast<std::time_t>(t.sec);
    std::tm tm{};
    if (t.local) {
        if (::localtime_r(&tt, &tm) == nullptr) {
            return c;
        }
    } else if (::gmtime_r(&tt, &tm) == nullptr) {
        return c;
    }
    c.year = tm.tm_year + 1900;
    c.month = tm.tm_mon + 1;
    c.day = tm.tm_mday;
    c.hour = tm.tm_hour;
    c.minute = tm.tm_min;
    c.second = tm.tm_sec;
    c.wday = tm.tm_wday;
    c.yday = tm.tm_yday + 1;
#if defined(__GLIBC__) || defined(__APPLE__) || defined(__FreeBSD__)
    c.offset = tm.tm_gmtoff;
    if (tm.tm_zone != nullptr && tm.tm_zone[0] != '\0') {
        c.zone = tm.tm_zone;
    }
#endif
    if (!t.local) {
        // go names the UTC location "UTC" even though glibc's gmtime reports
        // the historical abbreviation "GMT".
        c.offset = 0;
        c.zone = "UTC";
    } else if (c.offset == 0) {
        c.zone = "UTC";
    }
    return c;
}

inline std::string time_pad(std::int64_t v, int width) {
    std::string s = std::to_string(v);
    while (static_cast<int>(s.size()) < width) {
        s.insert(s.begin(), '0');
    }
    return s;
}

inline std::string time_offset_text(long off, bool colon, bool hours_only) {
    const char sign = off < 0 ? '-' : '+';
    const long mag = off < 0 ? -off : off;
    const long hours = mag / 3600;
    const long minutes = (mag % 3600) / 60;
    std::string out;
    out.push_back(sign);
    out += time_pad(hours, 2);
    if (!hours_only) {
        if (colon) {
            out.push_back(':');
        }
        out += time_pad(minutes, 2);
    }
    return out;
}

inline std::string time_format(const GoTime& t, const std::string& layout) {
    const GoCivil c = time_civil(t);
    const int hour12 = c.hour % 12 == 0 ? 12 : c.hour % 12;
    std::string out;
    std::size_t i = 0;
    auto at = [&](const char* token) {
        return layout.compare(i, std::strlen(token), token) == 0;
    };
    auto fraction = [&](int digits, bool trim, char sep) {
        std::string f = time_pad(t.zero ? 0 : t.nsec, 9).substr(0, digits);
        if (trim) {
            while (!f.empty() && f.back() == '0') {
                f.pop_back();
            }
        }
        if (!f.empty()) {
            out.push_back(sep);
            out += f;
        }
    };
    while (i < layout.size()) {
        if (at("2006")) {
            out += time_pad(c.year, 4);
            i += 4;
        } else if (at("06")) {
            out += time_pad(c.year % 100, 2);
            i += 2;
        } else if (at("January")) {
            out += time_month_string(GoMonth{ c.month });
            i += 7;
        } else if (at("Jan")) {
            out += time_month_string(GoMonth{ c.month }).substr(0, 3);
            i += 3;
        } else if (at("Monday")) {
            out += time_weekday_string(GoWeekday{ c.wday });
            i += 6;
        } else if (at("Mon")) {
            out += time_weekday_string(GoWeekday{ c.wday }).substr(0, 3);
            i += 3;
        } else if (at("01")) {
            out += time_pad(c.month, 2);
            i += 2;
        } else if (at("02")) {
            out += time_pad(c.day, 2);
            i += 2;
        } else if (at("_2")) {
            std::string d = std::to_string(c.day);
            if (d.size() < 2) {
                d.insert(d.begin(), ' ');
            }
            out += d;
            i += 2;
        } else if (at("002")) {
            out += time_pad(c.yday, 3);
            i += 3;
        } else if (at("__2")) {
            std::string d = std::to_string(c.yday);
            while (d.size() < 3) {
                d.insert(d.begin(), ' ');
            }
            out += d;
            i += 3;
        } else if (at("15")) {
            out += time_pad(c.hour, 2);
            i += 2;
        } else if (at("03")) {
            out += time_pad(hour12, 2);
            i += 2;
        } else if (at("04")) {
            out += time_pad(c.minute, 2);
            i += 2;
        } else if (at("05")) {
            out += time_pad(c.second, 2);
            i += 2;
        } else if (at("PM")) {
            out += c.hour < 12 ? "AM" : "PM";
            i += 2;
        } else if (at("pm")) {
            out += c.hour < 12 ? "am" : "pm";
            i += 2;
        } else if (at(".000000000")) {
            fraction(9, false, '.');
            i += 10;
        } else if (at(".000000")) {
            fraction(6, false, '.');
            i += 7;
        } else if (at(".000")) {
            fraction(3, false, '.');
            i += 4;
        } else if (at(".999999999")) {
            fraction(9, true, '.');
            i += 10;
        } else if (at(".999999")) {
            fraction(6, true, '.');
            i += 7;
        } else if (at(".999")) {
            fraction(3, true, '.');
            i += 4;
        } else if (at(",000000000")) {
            fraction(9, false, ',');
            i += 10;
        } else if (at(",000000")) {
            fraction(6, false, ',');
            i += 7;
        } else if (at(",000")) {
            fraction(3, false, ',');
            i += 4;
        } else if (at(",999999999")) {
            fraction(9, true, ',');
            i += 10;
        } else if (at(",999999")) {
            fraction(6, true, ',');
            i += 7;
        } else if (at(",999")) {
            fraction(3, true, ',');
            i += 4;
        } else if (at("Z07:00")) {
            out += c.offset == 0 ? "Z"
                                 : time_offset_text(c.offset, true, false);
            i += 6;
        } else if (at("Z0700")) {
            out += c.offset == 0 ? "Z"
                                 : time_offset_text(c.offset, false, false);
            i += 5;
        } else if (at("Z07")) {
            out += c.offset == 0 ? "Z"
                                 : time_offset_text(c.offset, false, true);
            i += 3;
        } else if (at("-07:00")) {
            out += time_offset_text(c.offset, true, false);
            i += 6;
        } else if (at("-0700")) {
            out += time_offset_text(c.offset, false, false);
            i += 5;
        } else if (at("-07")) {
            out += time_offset_text(c.offset, false, true);
            i += 3;
        } else if (at("MST")) {
            out += c.zone;
            i += 3;
        } else if (layout[i] == '1') {
            out += std::to_string(c.month);
            i += 1;
        } else if (layout[i] == '2') {
            out += std::to_string(c.day);
            i += 1;
        } else if (layout[i] == '3') {
            out += std::to_string(hour12);
            i += 1;
        } else if (layout[i] == '4') {
            out += std::to_string(c.minute);
            i += 1;
        } else if (layout[i] == '5') {
            out += std::to_string(c.second);
            i += 1;
        } else {
            out.push_back(layout[i]);
            i += 1;
        }
    }
    return out;
}

inline std::string time_string(const GoTime& t) {
    return time_format(t, "2006-01-02 15:04:05.999999999 -0700 MST");
}

inline std::string virex_go_string(const GoTime& t) {
    return time_string(t);
}

inline std::ostream& operator<<(std::ostream& out, const GoTime& t) {
    out << time_string(t);
    return out;
}

// ---------------------------------------------------------------- parsing

// time.Parse follows go's layout scanner: the layout is split into literal
// prefixes and standard value chunks, the literal is matched against the
// value, and each chunk consumes the shape it describes. the code below
// mirrors go's format.go step for step so both the parsed instants and the
// error text agree.

enum {
    tps_none = 0,
    tps_long_month,
    tps_month,
    tps_num_month,
    tps_zero_month,
    tps_long_weekday,
    tps_weekday,
    tps_day,
    tps_under_day,
    tps_zero_day,
    tps_under_yday,
    tps_zero_yday,
    tps_hour,
    tps_hour12,
    tps_zero_hour12,
    tps_minute,
    tps_zero_minute,
    tps_second,
    tps_zero_second,
    tps_long_year,
    tps_year,
    tps_pm,
    tps_lower_pm,
    tps_tz,
    tps_iso_tz,
    tps_iso_seconds_tz,
    tps_iso_short_tz,
    tps_iso_colon_tz,
    tps_iso_colon_seconds_tz,
    tps_num_tz,
    tps_num_seconds_tz,
    tps_num_short_tz,
    tps_num_colon_tz,
    tps_num_colon_seconds_tz,
    tps_frac0,
    tps_frac9
};

struct TimeChunk {
    std::string prefix;
    int std = tps_none;
    std::string suffix;
    int arg = 0;
    char sep = '.';
};

inline std::size_t time_lit_len(const char* s) {
    std::size_t n = 0;
    while (s[n] != '\0') {
        n += 1;
    }
    return n;
}

inline bool time_at(const std::string& s, std::size_t at, const char* lit) {
    const std::size_t n = time_lit_len(lit);
    if (at + n > s.size()) {
        return false;
    }
    return s.compare(at, n, lit) == 0;
}

inline bool time_starts_lower(const std::string& s, std::size_t at) {
    return at < s.size() && s[at] >= 'a' && s[at] <= 'z';
}

inline TimeChunk time_next_chunk(const std::string& layout) {
    TimeChunk out;
    std::size_t i = 0;
    while (i < layout.size()) {
        const char c = layout[i];
        if (c == 'J') {
            if (time_at(layout, i, "Jan")) {
                if (time_at(layout, i, "January")) {
                    out.prefix = layout.substr(0, i);
                    out.std = tps_long_month;
                    out.suffix = layout.substr(i + 7);
                    return out;
                }
                if (!time_starts_lower(layout, i + 3)) {
                    out.prefix = layout.substr(0, i);
                    out.std = tps_month;
                    out.suffix = layout.substr(i + 3);
                    return out;
                }
            }
        } else if (c == 'M') {
            if (time_at(layout, i, "Mon")) {
                if (time_at(layout, i, "Monday")) {
                    out.prefix = layout.substr(0, i);
                    out.std = tps_long_weekday;
                    out.suffix = layout.substr(i + 6);
                    return out;
                }
                if (!time_starts_lower(layout, i + 3)) {
                    out.prefix = layout.substr(0, i);
                    out.std = tps_weekday;
                    out.suffix = layout.substr(i + 3);
                    return out;
                }
            }
            if (time_at(layout, i, "MST")) {
                out.prefix = layout.substr(0, i);
                out.std = tps_tz;
                out.suffix = layout.substr(i + 3);
                return out;
            }
        } else if (c == '0') {
            if (i + 1 < layout.size() && layout[i + 1] >= '1'
                && layout[i + 1] <= '6') {
                static const int map[6] = { tps_zero_month, tps_zero_day,
                    tps_zero_hour12, tps_zero_minute, tps_zero_second,
                    tps_year };
                out.prefix = layout.substr(0, i);
                out.std = map[static_cast<std::size_t>(layout[i + 1] - '1')];
                out.suffix = layout.substr(i + 2);
                return out;
            }
            if (time_at(layout, i, "002")) {
                out.prefix = layout.substr(0, i);
                out.std = tps_zero_yday;
                out.suffix = layout.substr(i + 3);
                return out;
            }
        } else if (c == '1') {
            if (i + 1 < layout.size() && layout[i + 1] == '5') {
                out.prefix = layout.substr(0, i);
                out.std = tps_hour;
                out.suffix = layout.substr(i + 2);
                return out;
            }
            out.prefix = layout.substr(0, i);
            out.std = tps_num_month;
            out.suffix = layout.substr(i + 1);
            return out;
        } else if (c == '2') {
            if (time_at(layout, i, "2006")) {
                out.prefix = layout.substr(0, i);
                out.std = tps_long_year;
                out.suffix = layout.substr(i + 4);
                return out;
            }
            out.prefix = layout.substr(0, i);
            out.std = tps_day;
            out.suffix = layout.substr(i + 1);
            return out;
        } else if (c == '_') {
            if (i + 1 < layout.size() && layout[i + 1] == '2') {
                if (time_at(layout, i + 1, "2006")) {
                    out.prefix = layout.substr(0, i + 1);
                    out.std = tps_long_year;
                    out.suffix = layout.substr(i + 5);
                    return out;
                }
                out.prefix = layout.substr(0, i);
                out.std = tps_under_day;
                out.suffix = layout.substr(i + 2);
                return out;
            }
            if (i + 2 < layout.size() && layout[i + 1] == '_'
                && layout[i + 2] == '2') {
                out.prefix = layout.substr(0, i);
                out.std = tps_under_yday;
                out.suffix = layout.substr(i + 3);
                return out;
            }
        } else if (c == '3') {
            out.prefix = layout.substr(0, i);
            out.std = tps_hour12;
            out.suffix = layout.substr(i + 1);
            return out;
        } else if (c == '4') {
            out.prefix = layout.substr(0, i);
            out.std = tps_minute;
            out.suffix = layout.substr(i + 1);
            return out;
        } else if (c == '5') {
            out.prefix = layout.substr(0, i);
            out.std = tps_second;
            out.suffix = layout.substr(i + 1);
            return out;
        } else if (c == 'P') {
            if (time_at(layout, i, "PM")) {
                out.prefix = layout.substr(0, i);
                out.std = tps_pm;
                out.suffix = layout.substr(i + 2);
                return out;
            }
        } else if (c == 'p') {
            if (time_at(layout, i, "pm")) {
                out.prefix = layout.substr(0, i);
                out.std = tps_lower_pm;
                out.suffix = layout.substr(i + 2);
                return out;
            }
        } else if (c == '-') {
            if (time_at(layout, i, "-070000")) {
                out.prefix = layout.substr(0, i);
                out.std = tps_num_seconds_tz;
                out.suffix = layout.substr(i + 7);
                return out;
            }
            if (time_at(layout, i, "-07:00:00")) {
                out.prefix = layout.substr(0, i);
                out.std = tps_num_colon_seconds_tz;
                out.suffix = layout.substr(i + 9);
                return out;
            }
            if (time_at(layout, i, "-0700")) {
                out.prefix = layout.substr(0, i);
                out.std = tps_num_tz;
                out.suffix = layout.substr(i + 5);
                return out;
            }
            if (time_at(layout, i, "-07:00")) {
                out.prefix = layout.substr(0, i);
                out.std = tps_num_colon_tz;
                out.suffix = layout.substr(i + 6);
                return out;
            }
            if (time_at(layout, i, "-07")) {
                out.prefix = layout.substr(0, i);
                out.std = tps_num_short_tz;
                out.suffix = layout.substr(i + 3);
                return out;
            }
        } else if (c == 'Z') {
            if (time_at(layout, i, "Z070000")) {
                out.prefix = layout.substr(0, i);
                out.std = tps_iso_seconds_tz;
                out.suffix = layout.substr(i + 7);
                return out;
            }
            if (time_at(layout, i, "Z07:00:00")) {
                out.prefix = layout.substr(0, i);
                out.std = tps_iso_colon_seconds_tz;
                out.suffix = layout.substr(i + 9);
                return out;
            }
            if (time_at(layout, i, "Z0700")) {
                out.prefix = layout.substr(0, i);
                out.std = tps_iso_tz;
                out.suffix = layout.substr(i + 5);
                return out;
            }
            if (time_at(layout, i, "Z07:00")) {
                out.prefix = layout.substr(0, i);
                out.std = tps_iso_colon_tz;
                out.suffix = layout.substr(i + 6);
                return out;
            }
            if (time_at(layout, i, "Z07")) {
                out.prefix = layout.substr(0, i);
                out.std = tps_iso_short_tz;
                out.suffix = layout.substr(i + 3);
                return out;
            }
        } else if (c == '.' || c == ',') {
            if (i + 1 < layout.size()
                && (layout[i + 1] == '0' || layout[i + 1] == '9')) {
                const char ch = layout[i + 1];
                std::size_t j = i + 1;
                while (j < layout.size() && layout[j] == ch) {
                    j += 1;
                }
                const bool digit_after = j < layout.size()
                    && layout[j] >= '0' && layout[j] <= '9';
                if (!digit_after) {
                    out.prefix = layout.substr(0, i);
                    out.std = ch == '9' ? tps_frac9 : tps_frac0;
                    out.arg = static_cast<int>(j - (i + 1));
                    out.sep = c;
                    out.suffix = layout.substr(j);
                    return out;
                }
            }
        }
        i += 1;
    }
    out.prefix = layout;
    out.std = tps_none;
    out.suffix = "";
    return out;
}

inline std::string time_cutspace(const std::string& s) {
    std::size_t i = 0;
    while (i < s.size() && s[i] == ' ') {
        i += 1;
    }
    return s.substr(i);
}

inline bool time_skip(const std::string& value_in, const std::string& prefix_in,
                      std::string& value_out) {
    std::string value = value_in;
    std::string prefix = prefix_in;
    while (!prefix.empty()) {
        if (prefix[0] == ' ') {
            if (!value.empty() && value[0] != ' ') {
                value_out = value;
                return false;
            }
            prefix = time_cutspace(prefix);
            value = time_cutspace(value);
            continue;
        }
        if (value.empty() || value[0] != prefix[0]) {
            value_out = value;
            return false;
        }
        prefix = prefix.substr(1);
        value = value.substr(1);
    }
    value_out = value;
    return true;
}

inline std::string time_quote(const std::string& s) {
    static const char* lowerhex = "0123456789abcdef";
    std::string out;
    out.push_back('"');
    std::size_t i = 0;
    while (i < s.size()) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c >= 0x80 || c < ' ') {
            out += "\\x";
            out.push_back(lowerhex[c >> 4]);
            out.push_back(lowerhex[c & 0xf]);
            i += 1;
        } else {
            if (c == '"' || c == '\\') {
                out.push_back('\\');
            }
            out.push_back(static_cast<char>(c));
            i += 1;
        }
    }
    out.push_back('"');
    return out;
}

inline Error time_parse_error(const std::string& layout,
                              const std::string& value,
                              const std::string& layout_elem,
                              const std::string& value_elem,
                              const std::string& message) {
    std::string text;
    if (message.empty()) {
        text = "parsing time " + time_quote(value) + " as "
            + time_quote(layout) + ": cannot parse " + time_quote(value_elem)
            + " as " + time_quote(layout_elem);
    } else {
        text = "parsing time " + time_quote(value) + message;
    }
    return error_from_string(text);
}

inline bool time_match(const std::string& s1, const std::string& s2) {
    std::size_t i = 0;
    while (i < s1.size()) {
        char c1 = s1[i];
        char c2 = s2[i];
        if (c1 != c2) {
            c1 = static_cast<char>(c1 | 32);
            c2 = static_cast<char>(c2 | 32);
            if (c1 != c2 || c1 < 'a' || c1 > 'z') {
                return false;
            }
        }
        i += 1;
    }
    return true;
}

inline bool time_lookup(const char* const* tab, int n,
                        const std::string& value, int& index,
                        std::string& rest) {
    int i = 0;
    while (i < n) {
        const std::string v = tab[i];
        if (value.size() >= v.size()
            && time_match(value.substr(0, v.size()), v)) {
            index = i;
            rest = value.substr(v.size());
            return true;
        }
        i += 1;
    }
    index = -1;
    rest = value;
    return false;
}

inline bool time_is_digit(const std::string& s, std::size_t i) {
    return i < s.size() && s[i] >= '0' && s[i] <= '9';
}

inline bool time_atoi(const std::string& s, std::int64_t& out) {
    std::size_t i = 0;
    bool neg = false;
    if (i < s.size() && (s[i] == '-' || s[i] == '+')) {
        neg = s[i] == '-';
        i += 1;
    }
    if (i >= s.size()) {
        return false;
    }
    std::int64_t x = 0;
    while (i < s.size()) {
        const char c = s[i];
        if (c < '0' || c > '9') {
            return false;
        }
        x = x * 10 + (c - '0');
        i += 1;
    }
    out = neg ? -x : x;
    return true;
}

inline bool time_getnum(const std::string& s, bool fixed, int& out,
                        std::string& rest) {
    if (!time_is_digit(s, 0)) {
        out = 0;
        rest = s;
        return false;
    }
    if (!time_is_digit(s, 1)) {
        if (fixed) {
            out = 0;
            rest = s;
            return false;
        }
        out = s[0] - '0';
        rest = s.substr(1);
        return true;
    }
    out = (s[0] - '0') * 10 + (s[1] - '0');
    rest = s.substr(2);
    return true;
}

inline bool time_getnum3(const std::string& s, bool fixed, int& out,
                         std::string& rest) {
    int n = 0;
    std::size_t i = 0;
    while (i < 3 && time_is_digit(s, i)) {
        n = n * 10 + (s[i] - '0');
        i += 1;
    }
    if (i == 0 || (fixed && i != 3)) {
        out = 0;
        rest = s;
        return false;
    }
    out = n;
    rest = s.substr(i);
    return true;
}

inline bool time_parse_nanoseconds(const std::string& value, int nbytes,
                                   int& ns, std::string& range_err) {
    if (value.empty() || (value[0] != '.' && value[0] != ',')) {
        return false;
    }
    std::string v = value;
    if (nbytes > 10) {
        v = v.substr(0, 10);
        nbytes = 10;
    }
    std::size_t end = static_cast<std::size_t>(nbytes);
    if (end > v.size()) {
        end = v.size();
    }
    if (end <= 1) {
        return false;
    }
    int x = 0;
    std::size_t i = 1;
    while (i < end) {
        const char c = v[i];
        if (c < '0' || c > '9') {
            return false;
        }
        x = x * 10 + (c - '0');
        i += 1;
    }
    ns = x;
    if (ns < 0) {
        range_err = "fractional second";
        return true;
    }
    int scale = 10 - nbytes;
    int k = 0;
    while (k < scale) {
        ns *= 10;
        k += 1;
    }
    return true;
}

inline int time_parse_signed_offset(const std::string& value) {
    if (value.empty()) {
        return 0;
    }
    const char sign = value[0];
    if (sign != '-' && sign != '+') {
        return 0;
    }
    std::size_t i = 1;
    std::uint64_t x = 0;
    while (i < value.size() && value[i] >= '0' && value[i] <= '9') {
        x = x * 10 + static_cast<std::uint64_t>(value[i] - '0');
        i += 1;
    }
    if (i == 1 || x > 23) {
        return 0;
    }
    return static_cast<int>(i);
}

inline int time_parse_gmt(const std::string& value) {
    const std::string rest = value.substr(3);
    if (rest.empty()) {
        return 3;
    }
    return 3 + time_parse_signed_offset(rest);
}

inline int time_parse_zone(const std::string& value, bool& ok) {
    ok = false;
    if (value.size() < 3) {
        return 0;
    }
    if (value.size() >= 4
        && (value.compare(0, 4, "ChST") == 0
            || value.compare(0, 4, "MeST") == 0)) {
        ok = true;
        return 4;
    }
    if (value.compare(0, 3, "GMT") == 0) {
        ok = true;
        return time_parse_gmt(value);
    }
    if (value[0] == '+' || value[0] == '-') {
        const int n = time_parse_signed_offset(value);
        ok = n > 0;
        return n;
    }
    int n_upper = 0;
    while (n_upper < 6 && static_cast<std::size_t>(n_upper) < value.size()) {
        const char c = value[static_cast<std::size_t>(n_upper)];
        if (c < 'A' || c > 'Z') {
            break;
        }
        n_upper += 1;
    }
    if (n_upper == 5) {
        if (value[4] == 'T') {
            ok = true;
            return 5;
        }
    } else if (n_upper == 4) {
        if (value[3] == 'T' || value.compare(0, 4, "WITA") == 0) {
            ok = true;
            return 4;
        }
    } else if (n_upper == 3) {
        ok = true;
        return 3;
    }
    return 0;
}

inline bool time_is_leap(std::int64_t y) {
    return y % 4 == 0 && (y % 100 != 0 || y % 400 == 0);
}

inline int time_days_before(int m) {
    int adj = 0;
    if (m >= 3) {
        adj = -2;
    }
    return (214 * m - 211) / 7 + adj;
}

inline int time_days_in(int m, std::int64_t year) {
    if (m == 2) {
        return time_is_leap(year) ? 29 : 28;
    }
    return 30 + ((m + (m >> 3)) & 1);
}

inline std::tuple<GoTime, Error> time_parse_value(
    const std::string& layout_in, const std::string& value_in,
    bool default_local) {
    const std::string alayout = layout_in;
    const std::string avalue = value_in;
    std::string layout = layout_in;
    std::string value = value_in;
    std::string range_err;
    bool am_set = false;
    bool pm_set = false;

    std::int64_t year = 0;
    int month = -1;
    int day = -1;
    int yday = -1;
    int hour = 0;
    int minute = 0;
    int second = 0;
    int nsec = 0;
    bool have_utc = false;
    std::string zone_name;
    int zone_offset = -1;

    while (true) {
        const TimeChunk ch = time_next_chunk(layout);
        const std::string stdstr = layout.substr(ch.prefix.size(),
            layout.size() - ch.prefix.size() - ch.suffix.size());
        std::string after;
        if (!time_skip(value, ch.prefix, after)) {
            return std::make_tuple(GoTime{},
                time_parse_error(alayout, avalue, ch.prefix, after, ""));
        }
        value = after;
        if (ch.std == tps_none) {
            if (!value.empty()) {
                return std::make_tuple(GoTime{},
                    time_parse_error(alayout, avalue, "", value,
                        ": extra text: " + time_quote(value)));
            }
            break;
        }
        layout = ch.suffix;
        const std::string hold = value;
        bool bad = false;
        const int std = ch.std;

        if (std == tps_year) {
            if (value.size() < 2) {
                bad = true;
            } else {
                const std::string p = value.substr(0, 2);
                value = value.substr(2);
                std::int64_t y = 0;
                if (!time_atoi(p, y)) {
                    bad = true;
                } else {
                    if (y >= 69) {
                        y += 1900;
                    } else {
                        y += 2000;
                    }
                    year = y;
                }
            }
        } else if (std == tps_long_year) {
            if (value.size() < 4 || !time_is_digit(value, 0)) {
                bad = true;
            } else {
                const std::string p = value.substr(0, 4);
                value = value.substr(4);
                std::int64_t y = 0;
                if (!time_atoi(p, y)) {
                    bad = true;
                } else {
                    year = y;
                }
            }
        } else if (std == tps_month || std == tps_long_month) {
            static const char* const short_names[12] = {
                "Jan", "Feb", "Mar", "Apr", "May", "Jun",
                "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
            static const char* const long_names[12] = {
                "January", "February", "March", "April", "May", "June",
                "July", "August", "September", "October", "November",
                "December"};
            const char* const* tab = std == tps_month
                ? short_names : long_names;
            int idx = 0;
            std::string rest;
            if (!time_lookup(tab, 12, value, idx, rest)) {
                bad = true;
            } else {
                month = idx + 1;
                value = rest;
            }
        } else if (std == tps_num_month || std == tps_zero_month) {
            int m = 0;
            std::string rest;
            if (!time_getnum(value, std == tps_zero_month, m, rest)) {
                bad = true;
            } else {
                month = m;
                value = rest;
                if (month <= 0 || month > 12) {
                    range_err = "month";
                }
            }
        } else if (std == tps_weekday || std == tps_long_weekday) {
            static const char* const short_days[7] = {
                "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
            static const char* const long_days[7] = {
                "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday",
                "Friday", "Saturday"};
            const char* const* tab = std == tps_weekday
                ? short_days : long_days;
            int idx = 0;
            std::string rest;
            if (!time_lookup(tab, 7, value, idx, rest)) {
                bad = true;
            } else {
                value = rest;
            }
        } else if (std == tps_day || std == tps_under_day
            || std == tps_zero_day) {
            if (std == tps_under_day && !value.empty() && value[0] == ' ') {
                value = value.substr(1);
            }
            int d = 0;
            std::string rest;
            if (!time_getnum(value, std == tps_zero_day, d, rest)) {
                bad = true;
            } else {
                day = d;
                value = rest;
            }
        } else if (std == tps_under_yday || std == tps_zero_yday) {
            int k = 0;
            while (k < 2) {
                if (std == tps_under_yday && !value.empty()
                    && value[0] == ' ') {
                    value = value.substr(1);
                }
                k += 1;
            }
            int yd = 0;
            std::string rest;
            if (!time_getnum3(value, std == tps_zero_yday, yd, rest)) {
                bad = true;
            } else {
                yday = yd;
                value = rest;
            }
        } else if (std == tps_hour) {
            int h = 0;
            std::string rest;
            if (!time_getnum(value, false, h, rest)) {
                bad = true;
            } else {
                hour = h;
                value = rest;
                if (hour < 0 || hour >= 24) {
                    range_err = "hour";
                }
            }
        } else if (std == tps_hour12 || std == tps_zero_hour12) {
            int h = 0;
            std::string rest;
            if (!time_getnum(value, std == tps_zero_hour12, h, rest)) {
                bad = true;
            } else {
                hour = h;
                value = rest;
                if (hour < 0 || hour > 12) {
                    range_err = "hour";
                }
            }
        } else if (std == tps_minute || std == tps_zero_minute) {
            int m = 0;
            std::string rest;
            if (!time_getnum(value, std == tps_zero_minute, m, rest)) {
                bad = true;
            } else {
                minute = m;
                value = rest;
                if (minute < 0 || minute >= 60) {
                    range_err = "minute";
                }
            }
        } else if (std == tps_second || std == tps_zero_second) {
            int s = 0;
            std::string rest;
            if (!time_getnum(value, std == tps_zero_second, s, rest)) {
                bad = true;
            } else {
                second = s;
                value = rest;
                if (second < 0 || second >= 60) {
                    range_err = "second";
                } else if (value.size() >= 2
                    && (value[0] == '.' || value[0] == ',')
                    && time_is_digit(value, 1)) {
                    const TimeChunk nch = time_next_chunk(layout);
                    if (nch.std != tps_frac0 && nch.std != tps_frac9) {
                        std::size_t n = 2;
                        while (n < value.size() && time_is_digit(value, n)) {
                            n += 1;
                        }
                        std::string re;
                        if (!time_parse_nanoseconds(value,
                            static_cast<int>(n), nsec, re)) {
                            bad = true;
                        } else {
                            if (!re.empty()) {
                                range_err = re;
                            }
                            value = value.substr(n);
                        }
                    }
                }
            }
        } else if (std == tps_pm || std == tps_lower_pm) {
            if (value.size() < 2) {
                bad = true;
            } else {
                const std::string p = value.substr(0, 2);
                value = value.substr(2);
                if (std == tps_pm) {
                    if (p == "PM") {
                        pm_set = true;
                    } else if (p == "AM") {
                        am_set = true;
                    } else {
                        bad = true;
                    }
                } else {
                    if (p == "pm") {
                        pm_set = true;
                    } else if (p == "am") {
                        am_set = true;
                    } else {
                        bad = true;
                    }
                }
            }
        } else if (std == tps_tz) {
            if (value.size() >= 3 && value.compare(0, 3, "UTC") == 0) {
                have_utc = true;
                value = value.substr(3);
            } else {
                bool ok = false;
                const int n = time_parse_zone(value, ok);
                if (!ok) {
                    bad = true;
                } else {
                    zone_name = value.substr(0, static_cast<std::size_t>(n));
                    value = value.substr(static_cast<std::size_t>(n));
                }
            }
        } else if (std == tps_iso_tz || std == tps_iso_seconds_tz
            || std == tps_iso_short_tz || std == tps_iso_colon_tz
            || std == tps_iso_colon_seconds_tz || std == tps_num_tz
            || std == tps_num_seconds_tz || std == tps_num_short_tz
            || std == tps_num_colon_tz || std == tps_num_colon_seconds_tz) {
            const bool is_iso = std == tps_iso_tz || std == tps_iso_seconds_tz
                || std == tps_iso_short_tz || std == tps_iso_colon_tz
                || std == tps_iso_colon_seconds_tz;
            bool handled_z = false;
            if (is_iso && !value.empty() && value[0] == 'Z') {
                value = value.substr(1);
                have_utc = true;
                handled_z = true;
            }
            if (!handled_z) {
                std::string sign;
                std::string hh;
                std::string mi;
                std::string ss;
                if (std == tps_iso_colon_tz || std == tps_num_colon_tz) {
                    if (value.size() < 6) {
                        bad = true;
                    } else if (value[3] != ':') {
                        bad = true;
                    } else {
                        sign = value.substr(0, 1);
                        hh = value.substr(1, 2);
                        mi = value.substr(4, 2);
                        ss = "00";
                        value = value.substr(6);
                    }
                } else if (std == tps_num_short_tz
                    || std == tps_iso_short_tz) {
                    if (value.size() < 3) {
                        bad = true;
                    } else {
                        sign = value.substr(0, 1);
                        hh = value.substr(1, 2);
                        mi = "00";
                        ss = "00";
                        value = value.substr(3);
                    }
                } else if (std == tps_iso_colon_seconds_tz
                    || std == tps_num_colon_seconds_tz) {
                    if (value.size() < 9) {
                        bad = true;
                    } else if (value[3] != ':' || value[6] != ':') {
                        bad = true;
                    } else {
                        sign = value.substr(0, 1);
                        hh = value.substr(1, 2);
                        mi = value.substr(4, 2);
                        ss = value.substr(7, 2);
                        value = value.substr(9);
                    }
                } else if (std == tps_iso_seconds_tz
                    || std == tps_num_seconds_tz) {
                    if (value.size() < 7) {
                        bad = true;
                    } else {
                        sign = value.substr(0, 1);
                        hh = value.substr(1, 2);
                        mi = value.substr(3, 2);
                        ss = value.substr(5, 2);
                        value = value.substr(7);
                    }
                } else {
                    if (value.size() < 5) {
                        bad = true;
                    } else {
                        sign = value.substr(0, 1);
                        hh = value.substr(1, 2);
                        mi = value.substr(3, 2);
                        ss = "00";
                        value = value.substr(5);
                    }
                }
                if (!bad) {
                    int hr = 0;
                    int mm = 0;
                    int se = 0;
                    std::string rest;
                    if (!time_getnum(hh, true, hr, rest)) {
                        bad = true;
                    } else if (!time_getnum(mi, true, mm, rest)) {
                        bad = true;
                    } else if (!time_getnum(ss, true, se, rest)) {
                        bad = true;
                    } else {
                        if (hr > 24) {
                            range_err = "time zone offset hour";
                        }
                        if (mm > 60) {
                            range_err = "time zone offset minute";
                        }
                        if (se > 60) {
                            range_err = "time zone offset second";
                        }
                        zone_offset = (hr * 60 + mm) * 60 + se;
                        if (sign[0] == '+') {
                            // positive offset
                        } else if (sign[0] == '-') {
                            zone_offset = -zone_offset;
                        } else {
                            bad = true;
                        }
                    }
                }
            }
        } else if (std == tps_frac0) {
            const int ndigit = 1 + ch.arg;
            if (static_cast<int>(value.size()) < ndigit) {
                bad = true;
            } else {
                std::string re;
                if (!time_parse_nanoseconds(value, ndigit, nsec, re)) {
                    bad = true;
                } else {
                    if (!re.empty()) {
                        range_err = re;
                    }
                    value = value.substr(static_cast<std::size_t>(ndigit));
                }
            }
        } else if (std == tps_frac9) {
            if (value.size() < 2
                || (value[0] != '.' && value[0] != ',')
                || value[1] < '0' || value[1] > '9') {
                // fractional second omitted
            } else {
                std::size_t i = 0;
                while (i + 1 < value.size() && value[i + 1] >= '0'
                    && value[i + 1] <= '9') {
                    i += 1;
                }
                std::string re;
                if (!time_parse_nanoseconds(value,
                    static_cast<int>(1 + i), nsec, re)) {
                    bad = true;
                } else {
                    if (!re.empty()) {
                        range_err = re;
                    }
                    value = value.substr(1 + i);
                }
            }
        }

        if (!range_err.empty()) {
            return std::make_tuple(GoTime{},
                time_parse_error(alayout, avalue, stdstr, value,
                    ": " + range_err + " out of range"));
        }
        if (bad) {
            return std::make_tuple(GoTime{},
                time_parse_error(alayout, avalue, stdstr, hold, ""));
        }
    }

    if (pm_set && hour < 12) {
        hour += 12;
    } else if (am_set && hour == 12) {
        hour = 0;
    }

    if (yday >= 0) {
        int d = 0;
        int m = 0;
        if (time_is_leap(year)) {
            if (yday == 31 + 29) {
                m = 2;
                d = 29;
            } else if (yday > 31 + 29) {
                yday -= 1;
            }
        }
        if (yday < 1 || yday > 365) {
            return std::make_tuple(GoTime{},
                time_parse_error(alayout, avalue, "", value,
                    ": day-of-year out of range"));
        }
        if (m == 0) {
            m = (yday - 1) / 31 + 1;
            if (time_days_before(m + 1) < yday) {
                m += 1;
            }
            d = yday - time_days_before(m);
        }
        if (month >= 0 && month != m) {
            return std::make_tuple(GoTime{},
                time_parse_error(alayout, avalue, "", value,
                    ": day-of-year does not match month"));
        }
        month = m;
        if (day >= 0 && day != d) {
            return std::make_tuple(GoTime{},
                time_parse_error(alayout, avalue, "", value,
                    ": day-of-year does not match day"));
        }
        day = d;
    } else {
        if (month < 0) {
            month = 1;
        }
        if (day < 0) {
            day = 1;
        }
    }

    if (day < 1 || day > time_days_in(month, year)) {
        return std::make_tuple(GoTime{},
            time_parse_error(alayout, avalue, "", value, ": day out of range"));
    }

    const GoLocation utc{false};
    const GoLocation def{default_local};
    if (have_utc) {
        return std::make_tuple(time_date_value(year, month, day, hour, minute,
            second, nsec, utc), Error{});
    }
    if (zone_offset != -1) {
        GoTime t = time_date_value(year, month, day, hour, minute, second,
            nsec, utc);
        t.sec -= static_cast<std::int64_t>(zone_offset);
        t.local = false;
        return std::make_tuple(t, Error{});
    }
    if (!zone_name.empty()) {
        GoTime t = time_date_value(year, month, day, hour, minute, second,
            nsec, utc);
        t.local = false;
        return std::make_tuple(t, Error{});
    }
    return std::make_tuple(time_date_value(year, month, day, hour, minute,
        second, nsec, def), Error{});
}

inline std::tuple<GoTime, Error> time_parse(const std::string& layout,
                                            const std::string& value) {
    return time_parse_value(layout, value, false);
}

inline std::tuple<GoTime, Error> time_parse_in_location(
    const std::string& layout, const std::string& value, GoLocation loc) {
    return time_parse_value(layout, value, loc.local);
}

inline std::int64_t time_year(const GoTime& t) {
    return time_civil(t).year;
}

inline std::int64_t time_year_day(const GoTime& t) {
    return time_civil(t).yday;
}

inline GoMonth time_month(const GoTime& t) {
    return GoMonth{ time_civil(t).month };
}

inline std::int64_t time_day(const GoTime& t) {
    return time_civil(t).day;
}

inline std::int64_t time_hour(const GoTime& t) {
    return time_civil(t).hour;
}

inline std::int64_t time_minute(const GoTime& t) {
    return time_civil(t).minute;
}

inline std::int64_t time_second(const GoTime& t) {
    return time_civil(t).second;
}

inline std::int64_t time_nanosecond(const GoTime& t) {
    return t.zero ? 0 : t.nsec;
}

inline GoWeekday time_weekday(const GoTime& t) {
    return GoWeekday{ time_civil(t).wday };
}

inline std::tuple<std::int64_t, std::int64_t, std::int64_t> time_clock(
    const GoTime& t) {
    const GoCivil c = time_civil(t);
    return std::make_tuple(static_cast<std::int64_t>(c.hour),
                           static_cast<std::int64_t>(c.minute),
                           static_cast<std::int64_t>(c.second));
}

inline std::tuple<std::int64_t, GoMonth, std::int64_t> time_date(
    const GoTime& t) {
    const GoCivil c = time_civil(t);
    return std::make_tuple(static_cast<std::int64_t>(c.year),
                           GoMonth{ c.month },
                           static_cast<std::int64_t>(c.day));
}

inline std::string time_scale(std::uint64_t value, std::uint64_t unit,
                              int digits) {
    const std::uint64_t whole = value / unit;
    const std::uint64_t rem = value % unit;
    std::string out = std::to_string(whole);
    if (rem != 0) {
        std::string f = time_pad(static_cast<std::int64_t>(rem), digits);
        while (!f.empty() && f.back() == '0') {
            f.pop_back();
        }
        if (!f.empty()) {
            out.push_back('.');
            out += f;
        }
    }
    return out;
}

inline std::string time_duration_string(std::int64_t d) {
    if (d == 0) {
        return "0s";
    }
    const bool neg = d < 0;
    const std::uint64_t u = neg
        ? static_cast<std::uint64_t>(-(d + 1)) + 1
        : static_cast<std::uint64_t>(d);
    std::string out;
    if (u < 1000ULL) {
        out = std::to_string(u) + "ns";
    } else if (u < 1000000ULL) {
        out = time_scale(u, 1000ULL, 3) + "\xC2\xB5s";
    } else if (u < 1000000000ULL) {
        out = time_scale(u, 1000000ULL, 6) + "ms";
    } else {
        const std::uint64_t sec = u / 1000000000ULL;
        const std::uint64_t nsec = u % 1000000000ULL;
        const std::uint64_t hours = sec / 3600;
        const std::uint64_t minutes = (sec % 3600) / 60;
        const std::uint64_t seconds = sec % 60;
        if (hours > 0) {
            out = std::to_string(hours) + "h" + std::to_string(minutes)
                + "m" + std::to_string(seconds);
        } else if (minutes > 0) {
            out = std::to_string(minutes) + "m"
                + std::to_string(seconds);
        } else {
            out = std::to_string(seconds);
        }
        if (nsec != 0) {
            std::string f = time_pad(static_cast<std::int64_t>(nsec), 9);
            while (!f.empty() && f.back() == '0') {
                f.pop_back();
            }
            out.push_back('.');
            out += f;
        }
        out += "s";
    }
    if (neg) {
        out.insert(out.begin(), '-');
    }
    return out;
}

inline double time_duration_hours(std::int64_t d) {
    return static_cast<double>(d) / 3600000000000.0;
}

inline double time_duration_minutes(std::int64_t d) {
    return static_cast<double>(d) / 60000000000.0;
}

inline double time_duration_seconds(std::int64_t d) {
    return static_cast<double>(d) / 1000000000.0;
}

inline std::int64_t time_duration_milliseconds(std::int64_t d) {
    return d / 1000000LL;
}

inline std::int64_t time_duration_microseconds(std::int64_t d) {
    return d / 1000LL;
}

inline std::int64_t time_duration_nanoseconds(std::int64_t d) { return d; }

inline std::int64_t time_duration_abs(std::int64_t d) {
    return d < 0 ? -d : d;
}

inline std::int64_t time_duration_truncate(std::int64_t d, std::int64_t m) {
    if (m <= 0) {
        return d;
    }
    return d - d % m;
}

inline std::int64_t time_duration_round(std::int64_t d, std::int64_t m) {
    if (m <= 0) {
        return d;
    }
    std::int64_t r = d % m;
    if (r == 0) {
        return d;
    }
    if (d < 0) {
        r = -r;
        if (r < m - r) {
            return d + r;
        }
        return d - m + r;
    }
    if (r < m - r) {
        return d - r;
    }
    return d + m - r;
}

inline std::tuple<std::int64_t, Error> time_parse_duration(
    const std::string& s) {
    const std::string orig = s;
    auto invalid = [&]() {
        return std::make_tuple(std::int64_t(0),
                               new_error("time: invalid duration "
                                         + quote_bytes(orig)));
    };
    auto missing_unit = [&]() {
        return std::make_tuple(
            std::int64_t(0),
            new_error("time: missing unit in duration " + quote_bytes(orig)));
    };
    if (s.empty()) {
        return invalid();
    }
    std::size_t i = 0;
    bool neg = false;
    if (s[i] == '+' || s[i] == '-') {
        neg = s[i] == '-';
        i += 1;
    }
    if (i == s.size()) {
        return invalid();
    }
    if (s == "0" || s == "+0" || s == "-0") {
        return std::make_tuple(std::int64_t(0), Error{});
    }
    const __int128 limit = static_cast<__int128>(
        std::numeric_limits<std::int64_t>::max());
    __int128 total = 0;
    while (i < s.size()) {
        const std::size_t start = i;
        __int128 whole = 0;
        while (i < s.size() && s[i] >= '0' && s[i] <= '9') {
            whole = whole * 10 + static_cast<int>(s[i] - '0');
            if (whole > limit) {
                return invalid();
            }
            i += 1;
        }
        const bool pre = i > start;
        __int128 frac = 0;
        __int128 scale = 1;
        bool post = false;
        if (i < s.size() && s[i] == '.') {
            i += 1;
            const std::size_t fs = i;
            while (i < s.size() && s[i] >= '0' && s[i] <= '9') {
                frac = frac * 10 + static_cast<int>(s[i] - '0');
                scale *= 10;
                i += 1;
            }
            post = i > fs;
        }
        if (!pre && !post) {
            return invalid();
        }
        const std::size_t unit_start = i;
        while (i < s.size() && !(s[i] >= '0' && s[i] <= '9')
               && s[i] != '.') {
            i += 1;
        }
        if (i == unit_start) {
            return missing_unit();
        }
        const std::string unit = s.substr(unit_start, i - unit_start);
        std::int64_t mult = 0;
        if (unit == "ns") {
            mult = 1;
        } else if (unit == "us" || unit == "\xC2\xB5s"
                   || unit == "\xCE\xBCs") {
            mult = 1000;
        } else if (unit == "ms") {
            mult = 1000000;
        } else if (unit == "s") {
            mult = 1000000000LL;
        } else if (unit == "m") {
            mult = 60000000000LL;
        } else if (unit == "h") {
            mult = 3600000000000LL;
        } else {
            return std::make_tuple(
                std::int64_t(0),
                new_error("time: unknown unit " + quote_bytes(unit)
                          + " in duration " + quote_bytes(orig)));
        }
        if (whole > limit / mult) {
            return invalid();
        }
        total += whole * mult;
        total += (frac * mult) / scale;
        if (total > limit) {
            return invalid();
        }
    }
    if (neg) {
        total = -total;
    }
    return std::make_tuple(static_cast<std::int64_t>(total), Error{});
}

// io package sentinels. EOF is compared by identity, so it gets a fixed
// negative identity that errors.New can never hand out.
inline Error io_eof() {
    Error e;
    e.nil = false;
    e.msg = "EOF";
    e.ident = -1;
    return e;
}

inline Error io_err_unexpected_eof() {
    Error e;
    e.nil = false;
    e.msg = "unexpected EOF";
    e.ident = -12;
    return e;
}

inline Error io_err_short_buffer() {
    Error e;
    e.nil = false;
    e.msg = "short buffer";
    e.ident = -13;
    return e;
}

// os package sentinels. they carry the errno the standard library uses so
// errors.Is and os.IsNotExist recognise an os error without a second type.
// each keeps a fixed identity, so the package value compares equal to itself
// while a freshly constructed syscall error with the same errno does not.
inline Error os_err_not_exist() {
    Error e = new_sys_error("file does not exist", ENOENT);
    e.ident = -8;
    return e;
}

inline Error os_err_exist() {
    Error e = new_sys_error("file already exists", EEXIST);
    e.ident = -9;
    return e;
}

inline Error os_err_permission() {
    Error e = new_sys_error("permission denied", EACCES);
    e.ident = -10;
    return e;
}

// go's file mode bits. the high half names the kind of file, the low nine
// bits are the permission triplet, exactly as os.FileMode lays them out.
inline constexpr std::uint32_t os_mode_dir = 1u << 31;
inline constexpr std::uint32_t os_mode_symlink = 1u << 27;
inline constexpr std::uint32_t os_mode_device = 1u << 26;
inline constexpr std::uint32_t os_mode_named_pipe = 1u << 25;
inline constexpr std::uint32_t os_mode_socket = 1u << 24;
inline constexpr std::uint32_t os_mode_setuid = 1u << 23;
inline constexpr std::uint32_t os_mode_setgid = 1u << 22;
inline constexpr std::uint32_t os_mode_char_device = 1u << 21;
inline constexpr std::uint32_t os_mode_sticky = 1u << 20;
inline constexpr std::uint32_t os_mode_irregular = 1u << 19;
inline constexpr std::uint32_t os_mode_perm_bits = 0777;

inline std::uint32_t os_mode_from_stat(mode_t m) {
    std::uint32_t out = static_cast<std::uint32_t>(m & 0777);
    if (S_ISDIR(m)) {
        out |= os_mode_dir;
    }
    if (S_ISLNK(m)) {
        out |= os_mode_symlink;
    }
    if (S_ISBLK(m) || S_ISCHR(m) || S_ISFIFO(m) || S_ISSOCK(m)) {
        out |= os_mode_device;
    }
    if (S_ISCHR(m)) {
        out |= os_mode_char_device;
    }
    if (S_ISFIFO(m)) {
        out |= os_mode_named_pipe;
    }
    if (S_ISSOCK(m)) {
        out |= os_mode_socket;
    }
    if ((m & S_ISUID) != 0) {
        out |= os_mode_setuid;
    }
    if ((m & S_ISGID) != 0) {
        out |= os_mode_setgid;
    }
    if ((m & S_ISVTX) != 0) {
        out |= os_mode_sticky;
    }
    return out;
}

inline mode_t os_mode_to_stat(std::uint32_t m) {
    mode_t out = static_cast<mode_t>(m & os_mode_perm_bits);
    if ((m & os_mode_setuid) != 0) {
        out |= S_ISUID;
    }
    if ((m & os_mode_setgid) != 0) {
        out |= S_ISGID;
    }
    if ((m & os_mode_sticky) != 0) {
        out |= S_ISVTX;
    }
    return out;
}

inline bool os_mode_is_dir(std::uint32_t m) {
    return (m & os_mode_dir) != 0;
}

inline bool os_mode_is_regular(std::uint32_t m) {
    const std::uint32_t kind = os_mode_dir | os_mode_symlink | os_mode_device
        | os_mode_named_pipe | os_mode_socket | os_mode_char_device
        | os_mode_irregular;
    return (m & kind) == 0;
}

inline std::uint32_t os_mode_perm(std::uint32_t m) {
    return m & os_mode_perm_bits;
}

// FileMode.String follows go exactly: the type flags in bit order, then the
// nine permission characters.
inline std::string os_mode_string(std::uint32_t m) {
    static const char flags[13] = { 'd', 'a', 'l', 'T', 'L', 'D', 'p', 'S',
        'u', 'g', 'c', 't', '?' };
    std::string out;
    for (int i = 0; i < 13; i += 1) {
        if ((m & (1u << (31 - i))) != 0) {
            out.push_back(flags[i]);
        }
    }
    if (out.empty()) {
        out.push_back('-');
    }
    static const char rwx[9] = { 'r', 'w', 'x', 'r', 'w', 'x', 'r', 'w',
        'x' };
    for (int i = 0; i < 9; i += 1) {
        out.push_back((m & (1u << (8 - i))) != 0 ? rwx[i] : '-');
    }
    return out;
}

// path.Base, enough for FileInfo.Name: strip trailing separators and return
// the last element. an empty path is "." and the root stays "/".
inline std::string os_base_name(const std::string& path) {
    if (path.empty()) {
        return ".";
    }
    std::size_t end = path.size();
    while (end > 1 && path[end - 1] == '/') {
        end -= 1;
    }
    if (end == 1 && path[0] == '/') {
        return "/";
    }
    const std::size_t slash = path.rfind('/', end - 1);
    if (slash == std::string::npos) {
        return path.substr(0, end);
    }
    return path.substr(slash + 1, end - slash - 1);
}

struct OsFileInfo {
    std::string name;
    std::int64_t size = 0;
    std::uint32_t mode = 0;
    std::int64_t mod_sec = 0;
    std::int64_t mod_nsec = 0;
    bool dir = false;
};

inline OsFileInfo* os_info_from_stat(const struct stat& st,
                                     const std::string& path) {
    OsFileInfo* info = new OsFileInfo();
    info->name = os_base_name(path);
    info->size = static_cast<std::int64_t>(st.st_size);
    info->mode = os_mode_from_stat(st.st_mode);
    info->dir = S_ISDIR(st.st_mode);
#if defined(__APPLE__)
    info->mod_sec = static_cast<std::int64_t>(st.st_mtimespec.tv_sec);
    info->mod_nsec = static_cast<std::int64_t>(st.st_mtimespec.tv_nsec);
#else
    info->mod_sec = static_cast<std::int64_t>(st.st_mtim.tv_sec);
    info->mod_nsec = static_cast<std::int64_t>(st.st_mtim.tv_nsec);
#endif
    return info;
}

inline void os_info_check(const OsFileInfo* info) {
    if (info == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
}

inline std::string os_info_name(const OsFileInfo* info) {
    os_info_check(info);
    return info->name;
}

inline std::int64_t os_info_size(const OsFileInfo* info) {
    os_info_check(info);
    return info->size;
}

inline std::uint32_t os_info_mode(const OsFileInfo* info) {
    os_info_check(info);
    return info->mode;
}

inline bool os_info_is_dir(const OsFileInfo* info) {
    os_info_check(info);
    return info->dir;
}

inline GoTime os_info_mod_time(const OsFileInfo* info) {
    os_info_check(info);
    return time_make(info->mod_sec, info->mod_nsec, true);
}

struct OsDirEntry {
    std::string name;
    std::string path;
    std::uint32_t mode = 0;
    bool dir = false;
};

inline void os_entry_check(const OsDirEntry& e) { (void)e; }

inline std::string os_entry_name(const OsDirEntry& e) {
    return e.name;
}

inline bool os_entry_is_dir(const OsDirEntry& e) {
    return e.dir;
}

inline std::uint32_t os_entry_type(const OsDirEntry& e) {
    const std::uint32_t kind = os_mode_dir | os_mode_symlink | os_mode_device
        | os_mode_named_pipe | os_mode_socket | os_mode_char_device
        | os_mode_irregular;
    return e.mode & kind;
}

inline std::tuple<OsFileInfo*, Error> os_entry_info(const OsDirEntry& e) {
    struct stat st;
    // go's DirEntry.Info reports the link itself, not its target.
    if (::lstat(e.path.c_str(), &st) != 0) {
        return std::make_tuple(static_cast<OsFileInfo*>(nullptr),
                               os_error("lstat", e.path, errno));
    }
    return std::make_tuple(os_info_from_stat(st, e.path), Error{});
}

// an *os.File in go is a pointer, so the runtime hands out heap handles that
// alias one descriptor. the standard streams are singletons; closing them is
// ignored so the printing layer keeps working.
struct OsFile {
    int fd = -1;
    std::string name;
    bool closed = false;
    bool standard = false;
    // a lazily opened directory stream, kept so repeated Readdir calls
    // continue where the previous one stopped, exactly like go's dirInfo.
    DIR* dir_stream = nullptr;
};

inline OsFile* os_file_new(int fd, const std::string& name, bool standard) {
    OsFile* f = new OsFile();
    f->fd = fd;
    f->name = name;
    f->standard = standard;
    return f;
}

inline void os_file_check(const OsFile* f) {
    if (f == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
}

inline Error os_file_closed(const OsFile* f, const std::string& op) {
    return new_error(op + " " + f->name + ": file already closed");
}

inline OsFile* os_stdin() {
    static OsFile* f = os_file_new(0, "/dev/stdin", true);
    return f;
}

inline OsFile* os_stdout() {
    static OsFile* f = os_file_new(1, "/dev/stdout", true);
    return f;
}

inline OsFile* os_stderr() {
    static OsFile* f = os_file_new(2, "/dev/stderr", true);
    return f;
}

inline std::tuple<OsFile*, Error> os_open(const std::string& name) {
    const int fd = ::open(name.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) {
        return std::make_tuple(static_cast<OsFile*>(nullptr),
                               os_error("open", name, errno));
    }
    return std::make_tuple(os_file_new(fd, name, false), Error{});
}

inline std::tuple<OsFile*, Error> os_create(const std::string& name) {
    const int fd = ::open(name.c_str(), O_RDWR | O_CREAT | O_TRUNC | O_CLOEXEC,
                          0666);
    if (fd < 0) {
        return std::make_tuple(static_cast<OsFile*>(nullptr),
                               os_error("open", name, errno));
    }
    return std::make_tuple(os_file_new(fd, name, false), Error{});
}

inline std::tuple<OsFile*, Error> os_open_file(const std::string& name,
                                               std::int64_t flag,
                                               std::uint32_t perm) {
    const int fd = ::open(name.c_str(),
                          static_cast<int>(flag) | O_CLOEXEC,
                          os_mode_to_stat(perm));
    if (fd < 0) {
        return std::make_tuple(static_cast<OsFile*>(nullptr),
                               os_error("open", name, errno));
    }
    return std::make_tuple(os_file_new(fd, name, false), Error{});
}

inline std::tuple<std::int64_t, Error> os_file_read_raw(
    OsFile* f, void* data, std::size_t len) {
    os_file_check(f);
    if (f->closed) {
        return std::make_tuple(std::int64_t(0), os_file_closed(f, "read"));
    }
    if (len == 0) {
        return std::make_tuple(std::int64_t(0), Error{});
    }
    const ssize_t n = ::read(f->fd, data, len);
    if (n < 0) {
        return std::make_tuple(std::int64_t(0),
                               os_error("read", f->name, errno));
    }
    if (n == 0) {
        return std::make_tuple(std::int64_t(0), io_eof());
    }
    return std::make_tuple(static_cast<std::int64_t>(n), Error{});
}

inline std::tuple<std::int64_t, Error> os_file_read(
    OsFile* f, const Slice<std::uint8_t>& p) {
    if (p.len == 0) {
        os_file_check(f);
        if (f->closed) {
            return std::make_tuple(std::int64_t(0),
                                   os_file_closed(f, "read"));
        }
        return std::make_tuple(std::int64_t(0), Error{});
    }
    return os_file_read_raw(f, p.buf->data() + p.off, p.len);
}

inline std::tuple<std::int64_t, Error> os_file_write_raw(
    OsFile* f, const void* data, std::size_t len) {
    os_file_check(f);
    if (f->closed) {
        return std::make_tuple(std::int64_t(0), os_file_closed(f, "write"));
    }
    if (len == 0) {
        return std::make_tuple(std::int64_t(0), Error{});
    }
    if (f->standard) {
        // generated code prints through iostreams, so flush them before a
        // direct write keeps the two output paths in program order.
        std::cout.flush();
        std::cerr.flush();
    }
    const ssize_t n = ::write(f->fd, data, len);
    if (n < 0) {
        return std::make_tuple(std::int64_t(0),
                               os_error("write", f->name, errno));
    }
    if (static_cast<std::size_t>(n) < len) {
        return std::make_tuple(static_cast<std::int64_t>(n),
                               new_error("write " + f->name + ": short "
                                         "write"));
    }
    return std::make_tuple(static_cast<std::int64_t>(n), Error{});
}

inline std::tuple<std::int64_t, Error> os_file_write(
    OsFile* f, const Slice<std::uint8_t>& p) {
    if (p.len == 0) {
        os_file_check(f);
        if (f->closed) {
            return std::make_tuple(std::int64_t(0),
                                   os_file_closed(f, "write"));
        }
        return std::make_tuple(std::int64_t(0), Error{});
    }
    return os_file_write_raw(f, p.buf->data() + p.off, p.len);
}

inline std::tuple<std::int64_t, Error> os_file_write_string(
    OsFile* f, const std::string& s) {
    return os_file_write_raw(f, s.data(), s.size());
}

// ReadAt reads without moving the file offset, and reports io.EOF when the
// requested length could not be filled, matching go's os.File.ReadAt.
inline std::tuple<std::int64_t, Error> os_file_read_at(
    OsFile* f, const Slice<std::uint8_t>& p, std::int64_t off) {
    os_file_check(f);
    if (f->closed) {
        return std::make_tuple(std::int64_t(0), os_file_closed(f, "read"));
    }
    if (off < 0) {
        return std::make_tuple(std::int64_t(0),
            new_error("readat " + f->name + ": negative offset"));
    }
    if (p.len == 0) {
        return std::make_tuple(std::int64_t(0), Error{});
    }
    const ssize_t n = ::pread(f->fd, p.buf->data() + p.off, p.len,
                              static_cast<off_t>(off));
    if (n < 0) {
        return std::make_tuple(std::int64_t(0),
                               os_error("read", f->name, errno));
    }
    if (static_cast<std::size_t>(n) < p.len) {
        return std::make_tuple(static_cast<std::int64_t>(n), io_eof());
    }
    return std::make_tuple(static_cast<std::int64_t>(n), Error{});
}

// WriteAt writes without moving the file offset.
inline std::tuple<std::int64_t, Error> os_file_write_at(
    OsFile* f, const Slice<std::uint8_t>& p, std::int64_t off) {
    os_file_check(f);
    if (f->closed) {
        return std::make_tuple(std::int64_t(0), os_file_closed(f, "write"));
    }
    if (off < 0) {
        return std::make_tuple(std::int64_t(0),
            new_error("writeat " + f->name + ": negative offset"));
    }
    if (p.len == 0) {
        return std::make_tuple(std::int64_t(0), Error{});
    }
    if (f->standard) {
        std::cout.flush();
        std::cerr.flush();
    }
    const ssize_t n = ::pwrite(f->fd, p.buf->data() + p.off, p.len,
                               static_cast<off_t>(off));
    if (n < 0) {
        return std::make_tuple(std::int64_t(0),
                               os_error("write", f->name, errno));
    }
    if (static_cast<std::size_t>(n) < p.len) {
        return std::make_tuple(static_cast<std::int64_t>(n),
                               new_error("write " + f->name + ": short "
                                         "write"));
    }
    return std::make_tuple(static_cast<std::int64_t>(n), Error{});
}

inline Error os_file_close(OsFile* f) {
    os_file_check(f);
    if (f->standard) {
        return Error{};
    }
    if (f->closed) {
        return os_file_closed(f, "close");
    }
    if (f->dir_stream != nullptr) {
        ::closedir(f->dir_stream);
        f->dir_stream = nullptr;
    }
    const int rc = ::close(f->fd);
    f->closed = true;
    if (rc != 0) {
        return os_error("close", f->name, errno);
    }
    return Error{};
}

inline std::string os_file_name(const OsFile* f) {
    os_file_check(f);
    return f->name;
}

inline std::tuple<std::int64_t, Error> os_file_seek(OsFile* f,
                                                    std::int64_t offset,
                                                    std::int64_t whence) {
    os_file_check(f);
    if (f->closed) {
        return std::make_tuple(std::int64_t(0), os_file_closed(f, "seek"));
    }
    const off_t pos = ::lseek(f->fd, static_cast<off_t>(offset),
                              static_cast<int>(whence));
    if (pos < 0) {
        return std::make_tuple(std::int64_t(0),
                               os_error("seek", f->name, errno));
    }
    return std::make_tuple(static_cast<std::int64_t>(pos), Error{});
}

inline Error os_file_sync(OsFile* f) {
    os_file_check(f);
    if (f->closed) {
        return os_file_closed(f, "sync");
    }
    if (::fsync(f->fd) != 0) {
        return os_error("sync", f->name, errno);
    }
    return Error{};
}

inline Error os_file_truncate(OsFile* f, std::int64_t size) {
    os_file_check(f);
    if (f->closed) {
        return os_file_closed(f, "truncate");
    }
    if (::ftruncate(f->fd, static_cast<off_t>(size)) != 0) {
        return os_error("truncate", f->name, errno);
    }
    return Error{};
}

inline std::tuple<OsFileInfo*, Error> os_file_stat(OsFile* f) {
    os_file_check(f);
    if (f->closed) {
        return std::make_tuple(static_cast<OsFileInfo*>(nullptr),
                               os_file_closed(f, "stat"));
    }
    struct stat st;
    if (::fstat(f->fd, &st) != 0) {
        return std::make_tuple(static_cast<OsFileInfo*>(nullptr),
                               os_error("stat", f->name, errno));
    }
    return std::make_tuple(os_info_from_stat(st, f->name), Error{});
}

inline Error os_file_chmod(OsFile* f, std::uint32_t mode) {
    os_file_check(f);
    if (f->closed) {
        return os_file_closed(f, "chmod");
    }
    if (::fchmod(f->fd, os_mode_to_stat(mode)) != 0) {
        return os_error("chmod", f->name, errno);
    }
    return Error{};
}

inline std::tuple<OsFileInfo*, Error> os_stat(const std::string& name) {
    struct stat st;
    if (::stat(name.c_str(), &st) != 0) {
        return std::make_tuple(static_cast<OsFileInfo*>(nullptr),
                               os_error("stat", name, errno));
    }
    return std::make_tuple(os_info_from_stat(st, name), Error{});
}

inline std::tuple<OsFileInfo*, Error> os_lstat(const std::string& name) {
    struct stat st;
    if (::lstat(name.c_str(), &st) != 0) {
        return std::make_tuple(static_cast<OsFileInfo*>(nullptr),
                               os_error("lstat", name, errno));
    }
    return std::make_tuple(os_info_from_stat(st, name), Error{});
}

// os.ReadDir sorts entries by name, so a directory listing is deterministic.
inline std::tuple<Slice<OsDirEntry>, Error> os_read_dir(
    const std::string& name) {
    DIR* dir = ::opendir(name.c_str());
    if (dir == nullptr) {
        return std::make_tuple(Slice<OsDirEntry>(),
                               os_error("open", name, errno));
    }
    auto buf = std::make_shared<std::vector<OsDirEntry>>();
    struct dirent* ent = nullptr;
    while ((ent = ::readdir(dir)) != nullptr) {
        const std::string entry_name = ent->d_name;
        if (entry_name == "." || entry_name == "..") {
            continue;
        }
        OsDirEntry e;
        e.name = entry_name;
        e.path = (!name.empty() && name.back() == '/') ? name + entry_name
                                                       : name + "/" + entry_name;
        struct stat st;
        if (::fstatat(::dirfd(dir), ent->d_name, &st,
                      AT_SYMLINK_NOFOLLOW) == 0) {
            e.mode = os_mode_from_stat(st.st_mode);
        }
        e.dir = (e.mode & os_mode_dir) != 0;
        buf->push_back(e);
    }
    ::closedir(dir);
    std::sort(buf->begin(), buf->end(),
              [](const OsDirEntry& a, const OsDirEntry& b) {
                  return a.name < b.name;
              });
    return std::make_tuple(
        Slice<OsDirEntry>(buf, 0, buf->size(), buf->size()), Error{});
}

// Readdir returns the next n entries in directory order. a positive n stops
// after n entries and reports io.EOF when the directory ends first; n <= 0
// returns everything remaining with a nil error, matching go.
inline std::tuple<Slice<OsFileInfo*>, Error> os_file_readdir(
    OsFile* f, std::int64_t n) {
    os_file_check(f);
    if (f->closed) {
        return std::make_tuple(Slice<OsFileInfo*>(),
                               os_file_closed(f, "readdirent"));
    }
    if (f->dir_stream == nullptr) {
        const int fd = ::dup(f->fd);
        if (fd < 0) {
            return std::make_tuple(Slice<OsFileInfo*>(),
                                   os_error("readdirent", f->name, errno));
        }
        DIR* d = ::fdopendir(fd);
        if (d == nullptr) {
            const int code = errno;
            ::close(fd);
            return std::make_tuple(Slice<OsFileInfo*>(),
                                   os_error("readdirent", f->name, code));
        }
        f->dir_stream = d;
    }
    DIR* d = f->dir_stream;
    auto buf = std::make_shared<std::vector<OsFileInfo*>>();
    Error err;
    while (true) {
        errno = 0;
        struct dirent* ent = ::readdir(d);
        if (ent == nullptr) {
            if (errno != 0) {
                err = os_error("readdirent", f->name, errno);
            }
            break;
        }
        const std::string entry_name = ent->d_name;
        if (entry_name == "." || entry_name == "..") {
            continue;
        }
        struct stat st;
        if (::fstatat(::dirfd(d), ent->d_name, &st,
                      AT_SYMLINK_NOFOLLOW) != 0) {
            err = os_error("readdirent", f->name, errno);
            break;
        }
        buf->push_back(os_info_from_stat(st, entry_name));
        if (n > 0 && static_cast<std::int64_t>(buf->size()) >= n) {
            break;
        }
    }
    // go reports io.EOF only when the call returns no entries at all; a short
    // non-empty result ends with a nil error.
    if (n > 0 && err.nil && buf->empty()) {
        err = io_eof();
    }
    return std::make_tuple(
        Slice<OsFileInfo*>(buf, 0, buf->size(), buf->size()), err);
}

inline std::tuple<Slice<std::string>, Error> os_file_readdirnames(
    OsFile* f, std::int64_t n) {
    auto [infos, err] = os_file_readdir(f, n);
    auto names = std::make_shared<std::vector<std::string>>();
    names->reserve(infos.len);
    std::size_t i = 0;
    while (i < infos.len) {
        names->push_back(infos[i]->name);
        i += 1;
    }
    return std::make_tuple(
        Slice<std::string>(names, 0, names->size(), names->size()), err);
}

// File.ReadDir returns DirEntry values instead of FileInfo. It shares the
// persistent directory stream with Readdir and follows the same end-of-directory
// rule: a short non-empty result has a nil error.
inline std::tuple<Slice<OsDirEntry>, Error> os_file_read_dir(
    OsFile* f, std::int64_t n) {
    auto [infos, err] = os_file_readdir(f, n);
    auto buf = std::make_shared<std::vector<OsDirEntry>>();
    buf->reserve(infos.len);
    std::string base = f->name;
    while (!base.empty() && base.back() == '/') {
        base.pop_back();
    }
    std::size_t i = 0;
    while (i < infos.len) {
        OsDirEntry e;
        e.name = infos[i]->name;
        e.path = base + "/" + e.name;
        e.mode = infos[i]->mode;
        e.dir = infos[i]->dir;
        buf->push_back(e);
        i += 1;
    }
    return std::make_tuple(
        Slice<OsDirEntry>(buf, 0, buf->size(), buf->size()), err);
}

// os.IsNotExist and friends only inspect the error they are given. unlike
// errors.Is they do not follow a fmt.Errorf %w chain, which matches the go
// package's documented behaviour.
inline bool os_is_not_exist(const Error& err) {
    return err.sys == ENOENT;
}

inline bool os_is_exist(const Error& err) {
    return err.sys == EEXIST || err.sys == ENOTEMPTY;
}

inline bool os_is_permission(const Error& err) {
    return err.sys == EACCES || err.sys == EPERM;
}

inline std::string os_random_suffix() {
    static const char alphabet[] = "0123456789abcdefghijklmnopqrstuvwxyz";
    unsigned char buf[9];
    bool ok = false;
#if defined(__linux__)
    std::size_t off = 0;
    while (off < sizeof(buf)) {
        ssize_t n = -1;
#if defined(SYS_getrandom)
        n = ::syscall(SYS_getrandom, buf + off, sizeof(buf) - off, 0u);
#else
        n = -1;
        errno = ENOSYS;
#endif
        if (n < 0 && errno == EINTR) {
            continue;
        }
        if (n < 0) {
            break;
        }
        if (n == 0) {
            break;
        }
        off += static_cast<std::size_t>(n);
    }
    ok = off == sizeof(buf);
#endif
    if (!ok) {
        const int fd = ::open("/dev/urandom", O_RDONLY | O_CLOEXEC);
        if (fd >= 0) {
            std::size_t off = 0;
            while (off < sizeof(buf)) {
                const ssize_t n = ::read(fd, buf + off, sizeof(buf) - off);
                if (n < 0 && errno == EINTR) {
                    continue;
                }
                if (n <= 0) {
                    break;
                }
                off += static_cast<std::size_t>(n);
            }
            ::close(fd);
            ok = off == sizeof(buf);
        }
    }
    if (!ok) {
        const std::uint64_t mix = static_cast<std::uint64_t>(::getpid())
            ^ static_cast<std::uint64_t>(
                std::chrono::steady_clock::now().time_since_epoch().count());
        for (std::size_t i = 0; i < sizeof(buf); ++i) {
            buf[i] = static_cast<unsigned char>((mix >> ((i * 7) % 57))
                                               ^ (mix >> i));
        }
    }
    std::string out;
    for (int i = 0; i < 9; i += 1) {
        out.push_back(alphabet[buf[static_cast<std::size_t>(i)] % 36]);
    }
    return out;
}

inline std::string os_temp_pattern(const std::string& pattern) {
    std::string name = pattern.empty() ? std::string("tmp") : pattern;
    const std::size_t star = name.rfind('*');
    const std::string suffix = os_random_suffix();
    if (star == std::string::npos) {
        return name + suffix;
    }
    return name.substr(0, star) + suffix + name.substr(star + 1);
}

inline std::tuple<std::string, Error> os_mkdir_temp(
    const std::string& dir, const std::string& pattern) {
    const std::string base = dir.empty() ? os_temp_dir() : dir;
    for (int attempt = 0; attempt < 10000; attempt += 1) {
        const std::string path = base + "/" + os_temp_pattern(pattern);
        if (::mkdir(path.c_str(), 0700) == 0) {
            return std::make_tuple(path, Error{});
        }
        if (errno != EEXIST) {
            return std::make_tuple(std::string(),
                                   os_error("mkdir", path, errno));
        }
    }
    return std::make_tuple(std::string(),
                           new_error("mkdirtemp " + base
                                     + ": too many collisions"));
}

inline std::tuple<OsFile*, Error> os_create_temp(
    const std::string& dir, const std::string& pattern) {
    const std::string base = dir.empty() ? os_temp_dir() : dir;
    for (int attempt = 0; attempt < 10000; attempt += 1) {
        const std::string path = base + "/" + os_temp_pattern(pattern);
        const int fd = ::open(path.c_str(),
                              O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
        if (fd >= 0) {
            return std::make_tuple(os_file_new(fd, path, false), Error{});
        }
        if (errno != EEXIST) {
            return std::make_tuple(static_cast<OsFile*>(nullptr),
                                   os_error("open", path, errno));
        }
    }
    return std::make_tuple(static_cast<OsFile*>(nullptr),
                           new_error("createtemp " + base
                                     + ": too many collisions"));
}

// io and bufio. the subset models concrete sources and sinks instead of the
// full io.Reader interface, so every call resolves to the overload that
// matches the static type. byte counts and error values follow go.

// the bufio package errors are exported sentinels, so a program can compare a
// returned error against them by identity. fixed negative identities keep them
// distinct from io.EOF (-1) and the walk sentinels (-2, -3).
inline Error bufio_err_buffer_full() {
    Error e;
    e.nil = false;
    e.msg = "bufio: buffer full";
    e.ident = -4;
    return e;
}

inline Error bufio_err_invalid_unread_byte() {
    Error e;
    e.nil = false;
    e.msg = "bufio: invalid use of UnreadByte";
    e.ident = -5;
    return e;
}

inline Error bufio_err_invalid_unread_rune() {
    Error e;
    e.nil = false;
    e.msg = "bufio: invalid use of UnreadRune";
    e.ident = -6;
    return e;
}

inline Error bufio_err_negative_count() {
    Error e;
    e.nil = false;
    e.msg = "bufio: negative count";
    e.ident = -7;
    return e;
}

// the default buffer size matches go's bufio.defaultBufSize, so Buffered and
// Available report the same numbers as a real go program.
inline constexpr std::size_t bufio_buf_size = 4096;

struct BufReader {
    OsFile* src = nullptr;
    // buf always holds exactly the buffered bytes; pos is the read index.
    std::string buf;
    std::size_t pos = 0;
    // size is the buffer capacity chosen by NewReaderSize, never below go's
    // minReadBufferSize of 16.
    std::size_t size = bufio_buf_size;
    bool eof = false;
    Error err;
    // width of the rune returned by the last ReadRune, so UnreadRune can step
    // back exactly one rune and nothing else.
    std::size_t last_rune = 0;
};

inline void bufio_reader_check(const BufReader* r) {
    if (r == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
}

inline BufReader* bufio_new_reader(OsFile* src) {
    os_file_check(src);
    BufReader* r = new BufReader();
    r->src = src;
    return r;
}

// NewReaderSize clamps to go's minReadBufferSize, so a tiny request still
// buffers 16 bytes.
inline BufReader* bufio_new_reader_size(OsFile* src, std::int64_t size) {
    os_file_check(src);
    BufReader* r = new BufReader();
    r->src = src;
    if (size < 16) {
        size = 16;
    }
    r->size = static_cast<std::size_t>(size);
    return r;
}

// fill compacts the consumed prefix, then tops the buffer up to its capacity.
// a true result means at least one byte was added; false means the source is
// exhausted or the buffer already holds a full unread chunk.
inline bool bufio_reader_fill(BufReader* r) {
    if (r->eof) {
        return false;
    }
    if (r->pos > 0) {
        r->buf.erase(0, r->pos);
        r->pos = 0;
    }
    if (r->buf.size() >= r->size) {
        return false;
    }
    const std::size_t want = r->size - r->buf.size();
    std::vector<std::uint8_t> chunk(want);
    auto [n, err] = os_file_read_raw(r->src, chunk.data(), want);
    if (n > 0) {
        r->buf.append(reinterpret_cast<const char*>(chunk.data()),
                      static_cast<std::size_t>(n));
    }
    if (!err.nil) {
        r->eof = true;
        if (err.ident != -1) {
            r->err = err;
        }
    }
    return n > 0;
}

// the buffered error for a read that ran out of data, matching readErr().
inline Error bufio_reader_err(const BufReader* r) {
    return r->err.nil ? io_eof() : r->err;
}

inline std::tuple<std::string, Error> bufio_reader_read_string(
    BufReader* r, std::int64_t delim) {
    bufio_reader_check(r);
    r->last_rune = 0;
    const char d = static_cast<char>(delim);
    std::string out;
    while (true) {
        const std::size_t idx = r->buf.find(d, r->pos);
        if (idx != std::string::npos) {
            out.append(r->buf, r->pos, idx - r->pos + 1);
            r->pos = idx + 1;
            return std::make_tuple(out, Error{});
        }
        out.append(r->buf, r->pos, r->buf.size() - r->pos);
        r->pos = r->buf.size();
        if (!bufio_reader_fill(r)) {
            return std::make_tuple(out, bufio_reader_err(r));
        }
    }
}

inline std::tuple<Slice<std::uint8_t>, Error> bufio_reader_read_bytes(
    BufReader* r, std::int64_t delim) {
    auto [text, err] = bufio_reader_read_string(r, delim);
    return std::make_tuple(bytes_from_string(text), err);
}

inline std::tuple<std::uint8_t, Error> bufio_reader_read_byte(
    BufReader* r) {
    bufio_reader_check(r);
    r->last_rune = 0;
    while (r->pos >= r->buf.size()) {
        if (!bufio_reader_fill(r)) {
            return std::make_tuple(std::uint8_t(0), bufio_reader_err(r));
        }
    }
    return std::make_tuple(static_cast<std::uint8_t>(r->buf[r->pos++]),
                           Error{});
}

inline std::tuple<std::int32_t, std::int64_t, Error> bufio_reader_read_rune(
    BufReader* r) {
    bufio_reader_check(r);
    // a rune is at most four bytes, so top the buffer up to that much before
    // decoding. this keeps a rune split across a chunk boundary intact.
    while (r->buf.size() - r->pos < 4) {
        if (!bufio_reader_fill(r)) {
            break;
        }
    }
    if (r->pos >= r->buf.size()) {
        return std::make_tuple(std::int32_t(0), std::int64_t(0),
                               bufio_reader_err(r));
    }
    std::int64_t cp = 0;
    std::size_t width = decode_rune(r->buf, r->pos, cp);
    if (width == 0) {
        cp = 0xfffd;
        width = 1;
    }
    r->pos += width;
    r->last_rune = width;
    return std::make_tuple(static_cast<std::int32_t>(cp),
                           static_cast<std::int64_t>(width), Error{});
}

// ReadLine layers over ReadSlice, which is defined below.
inline std::tuple<Slice<std::uint8_t>, Error> bufio_reader_read_slice(
    BufReader* r, std::int64_t delim);

inline std::tuple<Slice<std::uint8_t>, bool, Error> bufio_reader_read_line(
    BufReader* r) {
    bufio_reader_check(r);
    auto [bytes, err] = bufio_reader_read_slice(r, '\n');
    std::string text = string_from_bytes(bytes);
    // a line longer than the buffer comes back in chunks, each one flagged as
    // a prefix, which is exactly how go's ReadLine layers over ReadSlice.
    if (!err.nil && err.ident == -4) {
        if (!text.empty() && text.back() == '\r') {
            text.pop_back();
        }
        return std::make_tuple(bytes_from_string(text), true, Error{});
    }
    if (text.empty() && !err.nil) {
        return std::make_tuple(bytes, false, err);
    }
    // ReadLine drops the end-of-line bytes: a lone \n, or a \r\n pair.
    if (!text.empty() && text.back() == '\n') {
        text.pop_back();
        if (!text.empty() && text.back() == '\r') {
            text.pop_back();
        }
    }
    return std::make_tuple(bytes_from_string(text), false, Error{});
}

inline std::tuple<Slice<std::uint8_t>, Error> bufio_reader_peek(
    BufReader* r, std::int64_t n) {
    bufio_reader_check(r);
    r->last_rune = 0;
    if (n < 0) {
        return std::make_tuple(Slice<std::uint8_t>(),
                               bufio_err_negative_count());
    }
    // go fills the buffer first, then reports ErrBufferFull together with the
    // bytes it managed to buffer.
    const std::size_t want = static_cast<std::size_t>(n);
    while (r->buf.size() - r->pos < want
           && r->buf.size() - r->pos < r->size) {
        if (!bufio_reader_fill(r)) {
            break;
        }
    }
    if (want > r->size) {
        return std::make_tuple(bytes_from_string(r->buf.substr(r->pos)),
                               bufio_err_buffer_full());
    }
    if (r->buf.size() - r->pos < want) {
        return std::make_tuple(bytes_from_string(r->buf.substr(r->pos)),
                               bufio_reader_err(r));
    }
    return std::make_tuple(
        bytes_from_string(r->buf.substr(r->pos, want)), Error{});
}

inline std::tuple<std::int64_t, Error> bufio_reader_read_raw(
    BufReader* r, void* data, std::size_t len) {
    bufio_reader_check(r);
    r->last_rune = 0;
    if (len == 0) {
        return std::make_tuple(std::int64_t(0), Error{});
    }
    // go reads straight into a large destination once the buffer is drained,
    // so Buffered stays zero for bulk copies.
    if (r->pos >= r->buf.size()) {
        if (r->eof || !r->err.nil) {
            return std::make_tuple(std::int64_t(0), bufio_reader_err(r));
        }
        if (len >= r->size) {
            return os_file_read_raw(r->src, data, len);
        }
        if (!bufio_reader_fill(r)) {
            return std::make_tuple(std::int64_t(0), bufio_reader_err(r));
        }
    }
    const std::size_t avail = r->buf.size() - r->pos;
    const std::size_t n = avail < len ? avail : len;
    std::copy(r->buf.begin() + static_cast<std::ptrdiff_t>(r->pos),
              r->buf.begin() + static_cast<std::ptrdiff_t>(r->pos + n),
              static_cast<char*>(data));
    r->pos += n;
    return std::make_tuple(static_cast<std::int64_t>(n), Error{});
}

inline std::tuple<std::int64_t, Error> bufio_reader_read(
    BufReader* r, const Slice<std::uint8_t>& p) {
    if (p.len == 0) {
        bufio_reader_check(r);
        return std::make_tuple(std::int64_t(0), Error{});
    }
    return bufio_reader_read_raw(r, p.buf->data() + p.off, p.len);
}

inline std::int64_t bufio_reader_buffered(const BufReader* r) {
    bufio_reader_check(r);
    return static_cast<std::int64_t>(r->buf.size() - r->pos);
}

inline std::int64_t bufio_reader_size(const BufReader* r) {
    bufio_reader_check(r);
    return static_cast<std::int64_t>(r->size);
}

// ReadSlice returns the bytes up to and including the delimiter without
// copying past the buffer. the subset returns a copy, so the result stays
// valid after the next read, which is the stricter of the two behaviours.
inline std::tuple<Slice<std::uint8_t>, Error> bufio_reader_read_slice(
    BufReader* r, std::int64_t delim) {
    bufio_reader_check(r);
    r->last_rune = 0;
    const char d = static_cast<char>(delim);
    while (true) {
        const std::size_t idx = r->buf.find(d, r->pos);
        if (idx != std::string::npos) {
            auto out = bytes_from_string(r->buf.substr(r->pos, idx - r->pos + 1));
            r->pos = idx + 1;
            return std::make_tuple(out, Error{});
        }
        if (r->buf.size() - r->pos >= r->size) {
            auto out = bytes_from_string(r->buf.substr(r->pos));
            r->pos = r->buf.size();
            return std::make_tuple(out, bufio_err_buffer_full());
        }
        if (!bufio_reader_fill(r)) {
            auto out = bytes_from_string(r->buf.substr(r->pos));
            r->pos = r->buf.size();
            return std::make_tuple(out, bufio_reader_err(r));
        }
    }
}

inline std::tuple<std::int64_t, Error> bufio_reader_discard(
    BufReader* r, std::int64_t n) {
    bufio_reader_check(r);
    r->last_rune = 0;
    if (n < 0) {
        return std::make_tuple(std::int64_t(0),
                               bufio_err_negative_count());
    }
    if (n == 0) {
        return std::make_tuple(std::int64_t(0), Error{});
    }
    std::int64_t dropped = 0;
    while (dropped < n) {
        if (r->pos >= r->buf.size()) {
            if (!bufio_reader_fill(r)) {
                return std::make_tuple(dropped, bufio_reader_err(r));
            }
        }
        const std::size_t want = static_cast<std::size_t>(n - dropped);
        const std::size_t avail = r->buf.size() - r->pos;
        const std::size_t take = want < avail ? want : avail;
        r->pos += take;
        dropped += static_cast<std::int64_t>(take);
    }
    return std::make_tuple(dropped, Error{});
}

inline Error bufio_reader_unread_byte(BufReader* r) {
    bufio_reader_check(r);
    r->last_rune = 0;
    if (r->pos == 0) {
        return bufio_err_invalid_unread_byte();
    }
    r->pos -= 1;
    return Error{};
}

inline Error bufio_reader_unread_rune(BufReader* r) {
    bufio_reader_check(r);
    if (r->last_rune == 0) {
        return bufio_err_invalid_unread_rune();
    }
    r->pos -= r->last_rune;
    r->last_rune = 0;
    return Error{};
}

// scanner split modes. the built-in go functions are the only split values
// modelled, because a custom split function would need a second callback ABI.
inline constexpr int bufio_scan_lines = 0;
inline constexpr int bufio_scan_words = 1;
inline constexpr int bufio_scan_runes = 2;
inline constexpr int bufio_scan_bytes = 3;

struct Scanner {
    OsFile* src = nullptr;
    std::string buf;
    std::size_t pos = 0;
    std::string token;
    Error err;
    bool eof = false;
    bool done = false;
    int split = bufio_scan_lines;
    // go caps a token at 64 KiB by default and reports ErrTooLong past it.
    std::size_t max_token = 64 * 1024;
};

inline void bufio_scanner_check(const Scanner* s) {
    if (s == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
}

inline Scanner* bufio_new_scanner(OsFile* src) {
    os_file_check(src);
    Scanner* s = new Scanner();
    s->src = src;
    return s;
}

inline bool bufio_scanner_fill(Scanner* s) {
    if (s->eof) {
        return false;
    }
    if (s->pos > 0) {
        s->buf.erase(0, s->pos);
        s->pos = 0;
    }
    std::uint8_t chunk[bufio_buf_size];
    auto [n, err] = os_file_read_raw(s->src, chunk, sizeof(chunk));
    if (!err.nil) {
        s->eof = true;
        if (err.ident != -1) {
            s->err = err;
        }
        return false;
    }
    s->buf.append(reinterpret_cast<const char*>(chunk),
                  static_cast<std::size_t>(n));
    return true;
}

inline bool bufio_space_char(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v'
        || c == '\f';
}

// ScanWords splits on unicode whitespace, so a latin-1 no-break space and the
// next-line character end a word just as they do in go.
inline bool bufio_space_rune(std::int64_t cp) {
    return cp == ' ' || cp == '\t' || cp == '\n' || cp == '\r' || cp == '\v'
        || cp == '\f' || cp == 0x85 || cp == 0xa0;
}

// reports whether the rune at `at` is whitespace and stores its byte width.
inline bool bufio_space_at(const std::string& s, std::size_t at,
                           std::size_t& width) {
    std::int64_t cp = 0;
    const std::size_t w = decode_rune(s, at, cp);
    if (w == 0) {
        width = 1;
        return false;
    }
    width = w;
    return bufio_space_rune(cp);
}

inline bool bufio_scanner_scan(Scanner* s) {
    bufio_scanner_check(s);
    if (s->done) {
        return false;
    }
    s->token.clear();
    while (true) {
        const std::size_t size = s->buf.size();
        const bool at_eof = s->eof;
        if (s->split == bufio_scan_lines) {
            const std::size_t idx = s->buf.find('\n', s->pos);
            if (idx != std::string::npos) {
                std::size_t end = idx;
                if (end > s->pos && s->buf[end - 1] == '\r') {
                    end -= 1;
                }
                s->token.assign(s->buf, s->pos, end - s->pos);
                s->pos = idx + 1;
                return true;
            }
            if (at_eof) {
                if (s->pos < size) {
                    std::size_t end = size;
                    if (end > s->pos && s->buf[end - 1] == '\r') {
                        end -= 1;
                    }
                    s->token.assign(s->buf, s->pos, end - s->pos);
                    s->pos = size;
                    return true;
                }
                s->done = true;
                return false;
            }
        } else if (s->split == bufio_scan_words) {
            while (s->pos < size) {
                std::size_t w = 0;
                if (!bufio_space_at(s->buf, s->pos, w)) {
                    break;
                }
                s->pos += w;
            }
            if (s->pos < size) {
                std::size_t end = s->pos;
                while (end < size) {
                    std::size_t w = 0;
                    if (bufio_space_at(s->buf, end, w)) {
                        break;
                    }
                    end += w;
                }
                if (end < size || at_eof) {
                    s->token.assign(s->buf, s->pos, end - s->pos);
                    s->pos = end;
                    return true;
                }
            } else if (at_eof) {
                s->done = true;
                return false;
            }
        } else if (s->split == bufio_scan_runes) {
            if (s->pos < size) {
                std::int64_t cp = 0;
                std::size_t width = decode_rune(s->buf, s->pos, cp);
                if (width == 0) {
                    cp = 0xfffd;
                    width = 1;
                }
                s->token = string_from_rune(cp);
                s->pos += width;
                return true;
            }
            if (at_eof) {
                s->done = true;
                return false;
            }
        } else {
            if (s->pos < size) {
                s->token.assign(1, s->buf[s->pos]);
                s->pos += 1;
                return true;
            }
            if (at_eof) {
                s->done = true;
                return false;
            }
        }
        if (at_eof) {
            s->done = true;
            return false;
        }
        if (s->buf.size() - s->pos > s->max_token) {
            s->err = new_error("bufio.Scanner: token too long");
            s->done = true;
            return false;
        }
        if (!bufio_scanner_fill(s) && !s->err.nil) {
            s->done = true;
            return false;
        }
    }
}

inline std::string bufio_scanner_text(const Scanner* s) {
    bufio_scanner_check(s);
    return s->token;
}

inline Slice<std::uint8_t> bufio_scanner_bytes(const Scanner* s) {
    bufio_scanner_check(s);
    return bytes_from_string(s->token);
}

inline Error bufio_scanner_err(const Scanner* s) {
    bufio_scanner_check(s);
    return s->err;
}

inline Scanner* bufio_scanner_split(Scanner* s, std::int64_t mode) {
    bufio_scanner_check(s);
    if (mode >= bufio_scan_lines && mode <= bufio_scan_bytes) {
        s->split = static_cast<int>(mode);
    }
    return s;
}

inline void bufio_scanner_buffer(Scanner* s, const Slice<std::uint8_t>& buf,
                                 std::int64_t max) {
    bufio_scanner_check(s);
    // the initial buffer is a hint only; the scanner grows on demand. the max
    // still bounds a single token, which is the observable half of Buffer.
    (void)buf;
    if (max > 0) {
        s->max_token = static_cast<std::size_t>(max);
    }
}

struct BufWriter {
    OsFile* dst = nullptr;
    std::string buf;
    // size is the flush threshold chosen by NewWriterSize.
    std::size_t size = bufio_buf_size;
    Error err;
};

inline void bufio_writer_check(const BufWriter* w) {
    if (w == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
}

inline BufWriter* bufio_new_writer(OsFile* dst) {
    os_file_check(dst);
    BufWriter* w = new BufWriter();
    w->dst = dst;
    return w;
}

// NewWriterSize treats a non-positive size as the default, matching go.
inline BufWriter* bufio_new_writer_size(OsFile* dst, std::int64_t size) {
    os_file_check(dst);
    BufWriter* w = new BufWriter();
    w->dst = dst;
    if (size <= 0) {
        size = static_cast<std::int64_t>(bufio_buf_size);
    }
    w->size = static_cast<std::size_t>(size);
    return w;
}

inline Error bufio_writer_flush(BufWriter* w) {
    bufio_writer_check(w);
    if (!w->err.nil) {
        return w->err;
    }
    std::size_t off = 0;
    while (off < w->buf.size()) {
        auto [n, err] = os_file_write_raw(w->dst, w->buf.data() + off,
                                          w->buf.size() - off);
        if (!err.nil) {
            w->err = err;
            return err;
        }
        if (n <= 0) {
            w->err = new_error("bufio: short write");
            return w->err;
        }
        off += static_cast<std::size_t>(n);
    }
    w->buf.clear();
    return Error{};
}

// Write mirrors go's buffered writer: a large write into an empty buffer goes
// straight to the destination, otherwise the buffer is filled and flushed until
// the remaining bytes fit. This keeps Buffered() the same as go.
inline std::tuple<std::int64_t, Error> bufio_writer_write_raw(
    BufWriter* w, const void* data, std::size_t len) {
    bufio_writer_check(w);
    if (!w->err.nil) {
        return std::make_tuple(std::int64_t(0), w->err);
    }
    const char* p = static_cast<const char*>(data);
    std::size_t remaining = len;
    std::int64_t nn = 0;
    while (remaining > 0 && w->err.nil) {
        const std::size_t held = w->buf.size();
        const std::size_t avail = held < w->size ? w->size - held : 0;
        if (remaining <= avail) {
            break;
        }
        std::size_t n = 0;
        if (w->buf.empty()) {
            auto [wn, err] = os_file_write_raw(w->dst, p, remaining);
            n = wn > 0 ? static_cast<std::size_t>(wn) : 0;
            w->err = err;
            if (n == 0 && w->err.nil) {
                w->err = new_error("bufio: short write");
            }
        } else {
            w->buf.append(p, avail);
            n = avail;
            const Error ferr = bufio_writer_flush(w);
            if (!ferr.nil) {
                w->err = ferr;
            }
        }
        nn += static_cast<std::int64_t>(n);
        p += n;
        remaining -= n;
    }
    if (!w->err.nil) {
        return std::make_tuple(nn, w->err);
    }
    if (remaining > 0) {
        w->buf.append(p, remaining);
        nn += static_cast<std::int64_t>(remaining);
    }
    return std::make_tuple(nn, Error{});
}

inline std::tuple<std::int64_t, Error> bufio_writer_write(
    BufWriter* w, const Slice<std::uint8_t>& p) {
    if (p.len == 0) {
        bufio_writer_check(w);
        return std::make_tuple(std::int64_t(0), Error{});
    }
    return bufio_writer_write_raw(w, p.buf->data() + p.off, p.len);
}

inline std::tuple<std::int64_t, Error> bufio_writer_write_string(
    BufWriter* w, const std::string& s) {
    return bufio_writer_write_raw(w, s.data(), s.size());
}

inline std::int64_t bufio_writer_buffered(const BufWriter* w) {
    bufio_writer_check(w);
    return static_cast<std::int64_t>(w->buf.size());
}

inline std::int64_t bufio_writer_available(const BufWriter* w) {
    bufio_writer_check(w);
    const std::int64_t cap = static_cast<std::int64_t>(w->size);
    const std::int64_t held = static_cast<std::int64_t>(w->buf.size());
    return held < cap ? cap - held : 0;
}

inline std::int64_t bufio_writer_size(const BufWriter* w) {
    bufio_writer_check(w);
    return static_cast<std::int64_t>(w->size);
}

// bufio.ReadWriter pairs one reader and one writer, exactly like go's embedded
// struct. the compiler forwards every method to the matching half, so the
// runtime only needs the two handles.
struct BufReadWriter {
    BufReader* reader = nullptr;
    BufWriter* writer = nullptr;
};

inline void bufio_read_writer_check(const BufReadWriter* rw) {
    if (rw == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
}

inline BufReadWriter* bufio_new_read_writer(BufReader* r, BufWriter* w) {
    bufio_reader_check(r);
    bufio_writer_check(w);
    BufReadWriter* rw = new BufReadWriter();
    rw->reader = r;
    rw->writer = w;
    return rw;
}

// io.Discard is a writer that accepts and drops every byte. it is modelled as
// the /dev/null file handle so every existing writer overload accepts it. the
// descriptor is opened once and never closed, matching the package value.
inline OsFile* io_discard() {
    static OsFile* discard = [] {
        const int fd = ::open("/dev/null", O_WRONLY | O_CLOEXEC);
        return os_file_new(fd, "/dev/null", false);
    }();
    return discard;
}

// io helpers over the concrete sources and sinks the subset understands.
inline std::tuple<Slice<std::uint8_t>, Error> io_read_all(OsFile* f) {    std::vector<std::uint8_t> data;
    std::uint8_t chunk[65536];
    while (true) {
        auto [n, err] = os_file_read_raw(f, chunk, sizeof(chunk));
        if (n > 0) {
            data.insert(data.end(), chunk, chunk + n);
        }
        if (!err.nil) {
            if (err.ident == -1) {
                break;
            }
            return std::make_tuple(Slice<std::uint8_t>(), err);
        }
    }
    return std::make_tuple(bytes_from_vector(std::move(data)), Error{});
}

inline std::tuple<Slice<std::uint8_t>, Error> io_read_all(BufReader* r) {
    bufio_reader_check(r);
    if (!r->err.nil) {
        return std::make_tuple(Slice<std::uint8_t>(), r->err);
    }
    std::vector<std::uint8_t> data(r->buf.begin()
                                       + static_cast<std::ptrdiff_t>(r->pos),
                                   r->buf.end());
    r->buf.clear();
    r->pos = 0;
    if (!r->eof) {
        std::uint8_t chunk[65536];
        while (true) {
            auto [n, err] = os_file_read_raw(r->src, chunk, sizeof(chunk));
            if (n > 0) {
                data.insert(data.end(), chunk, chunk + n);
            }
            if (!err.nil) {
                if (err.ident == -1) {
                    break;
                }
                return std::make_tuple(Slice<std::uint8_t>(), err);
            }
        }
        r->eof = true;
    }
    return std::make_tuple(bytes_from_vector(std::move(data)), Error{});
}

template <typename ReadFn, typename WriteFn>
inline std::tuple<std::int64_t, Error> io_copy_loop(ReadFn read, WriteFn write) {
    std::int64_t total = 0;
    std::uint8_t chunk[65536];
    while (true) {
        auto [n, err] = read(chunk, sizeof(chunk));
        if (n > 0) {
            auto [w, werr] = write(chunk, static_cast<std::size_t>(n));
            total += w;
            if (!werr.nil) {
                return std::make_tuple(total, werr);
            }
            if (w != n) {
                return std::make_tuple(total, new_error("io: short write"));
            }
        }
        if (!err.nil) {
            if (err.ident == -1) {
                return std::make_tuple(total, Error{});
            }
            return std::make_tuple(total, err);
        }
    }
}

inline std::tuple<std::int64_t, Error> io_copy(OsFile* dst, OsFile* src) {
    return io_copy_loop(
        [src](void* data, std::size_t len) {
            return os_file_read_raw(src, data, len);
        },
        [dst](const void* data, std::size_t len) {
            return os_file_write_raw(dst, data, len);
        });
}

inline std::tuple<std::int64_t, Error> io_copy(OsFile* dst, BufReader* src) {
    return io_copy_loop(
        [src](void* data, std::size_t len) {
            return bufio_reader_read_raw(src, data, len);
        },
        [dst](const void* data, std::size_t len) {
            return os_file_write_raw(dst, data, len);
        });
}

inline std::tuple<std::int64_t, Error> io_copy(BufWriter* dst, OsFile* src) {
    return io_copy_loop(
        [src](void* data, std::size_t len) {
            return os_file_read_raw(src, data, len);
        },
        [dst](const void* data, std::size_t len) {
            return bufio_writer_write_raw(dst, data, len);
        });
}

inline std::tuple<std::int64_t, Error> io_copy(BufWriter* dst,
                                               BufReader* src) {
    return io_copy_loop(
        [src](void* data, std::size_t len) {
            return bufio_reader_read_raw(src, data, len);
        },
        [dst](const void* data, std::size_t len) {
            return bufio_writer_write_raw(dst, data, len);
        });
}

inline std::tuple<std::int64_t, Error> io_write_string(OsFile* f,
                                                       const std::string& s) {
    return os_file_write_string(f, s);
}

inline std::tuple<std::int64_t, Error> io_write_string(BufWriter* w,
                                                       const std::string& s) {
    return bufio_writer_write_string(w, s);
}

// fmt.Fprint and friends. the writer is resolved statically, so the formatted
// text is built first and then handed to the matching sink. the reported count
// is the byte count of the text, as in go.
template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprint(OsFile* f,
                                                  const Args&... args) {
    return os_file_write_string(f, sprint(args...));
}

template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprint(BufWriter* w,
                                                  const Args&... args) {
    return bufio_writer_write_string(w, sprint(args...));
}

template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprintln(OsFile* f,
                                                    const Args&... args) {
    return os_file_write_string(f, sprintln(args...));
}

template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprintln(BufWriter* w,
                                                    const Args&... args) {
    return bufio_writer_write_string(w, sprintln(args...));
}

template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprintf(OsFile* f,
                                                   const std::string& fmt,
                                                   const Args&... args) {
    return os_file_write_string(f, sprintf(fmt, args...));
}

template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprintf(BufWriter* w,
                                                   const std::string& fmt,
                                                   const Args&... args) {
    return bufio_writer_write_string(w, sprintf(fmt, args...));
}

// filepath.WalkDir and filepath.Walk. SkipDir and SkipAll are sentinels
// compared by identity, so a callback can stop a subtree without a special
// return type.
inline Error filepath_skip_dir() {
    Error e;
    e.nil = false;
    e.msg = "skip this directory";
    e.ident = -2;
    return e;
}

inline Error filepath_skip_all() {
    Error e;
    e.nil = false;
    e.msg = "skip everything";
    e.ident = -3;
    return e;
}

using OsWalkFn = std::function<Error(const std::string&, OsDirEntry, Error)>;

// one node of the walk. the callback always runs for the node itself; a failed
// lstat hands it the error exactly as go does, only with a zero entry in place
// of go's nil DirEntry because the runtime models the entry as a value.
inline Error os_walk_dir_visit(const std::string& path,
                               const OsWalkFn& fn) {
    struct stat st;
    if (::lstat(path.c_str(), &st) != 0) {
        const Error stat_err = os_error("lstat", path, errno);
        const Error cb = fn(path, OsDirEntry{}, stat_err);
        if (cb.nil || cb.ident == -2) {
            return Error{};
        }
        return cb;
    }
    OsDirEntry entry;
    entry.name = os_base_name(path);
    entry.path = path;
    entry.mode = os_mode_from_stat(st.st_mode);
    entry.dir = S_ISDIR(st.st_mode);

    const Error err = fn(path, entry, Error{});
    if (!err.nil) {
        if (err.ident == -2 && entry.dir) {
            return Error{};
        }
        return err;
    }
    if (!entry.dir) {
        return Error{};
    }
    auto [entries, read_err] = os_read_dir(path);
    if (!read_err.nil) {
        const Error cb = fn(path, entry, read_err);
        if (cb.nil || cb.ident == -2) {
            return Error{};
        }
        return cb;
    }
    std::size_t i = 0;
    while (i < entries.len) {
        const Error sub = os_walk_dir_visit(entries[i].path, fn);
        if (!sub.nil) {
            if (sub.ident == -3) {
                return sub;
            }
            if (sub.ident == -2) {
                break;
            }
            return sub;
        }
        i += 1;
    }
    return Error{};
}

inline Error os_walk_dir(const std::string& root, const OsWalkFn& fn) {
    const Error err = os_walk_dir_visit(root, fn);
    if (!err.nil && (err.ident == -2 || err.ident == -3)) {
        return Error{};
    }
    return err;
}

// filepath.Walk is the older walker whose callback receives an os.FileInfo
// instead of an os.DirEntry. it runs the same traversal through an adapter.
using OsWalkInfoFn =
    std::function<Error(const std::string&, OsFileInfo*, Error)>;

inline Error filepath_walk(const std::string& root, const OsWalkInfoFn& fn) {
    OsWalkFn adapter = [&fn](const std::string& path, OsDirEntry d,
                             Error err) -> Error {
        if (!err.nil) {
            return fn(path, static_cast<OsFileInfo*>(nullptr), err);
        }
        auto [info, ierr] = os_entry_info(d);
        if (!ierr.nil) {
            return fn(path, static_cast<OsFileInfo*>(nullptr), ierr);
        }
        return fn(path, info, Error{});
    };
    return os_walk_dir(root, adapter);
}

inline Error os_chmod(const std::string& name, std::uint32_t mode) {
    if (::chmod(name.c_str(), os_mode_to_stat(mode)) != 0) {
        return os_error("chmod", name, errno);
    }
    return Error{};
}

inline Error os_chtimes(const std::string& name, const GoTime& atime,
                        const GoTime& mtime) {
    struct timespec ts[2];
    ts[0].tv_sec = static_cast<time_t>(time_unix_seconds(atime));
    ts[0].tv_nsec = static_cast<long>(time_nanosecond(atime));
    ts[1].tv_sec = static_cast<time_t>(time_unix_seconds(mtime));
    ts[1].tv_nsec = static_cast<long>(time_nanosecond(mtime));
    if (::utimensat(AT_FDCWD, name.c_str(), ts, 0) != 0) {
        return os_error("chtimes", name, errno);
    }
    return Error{};
}

inline Error os_truncate(const std::string& name, std::int64_t size) {
    if (::truncate(name.c_str(), static_cast<off_t>(size)) != 0) {
        return os_error("truncate", name, errno);
    }
    return Error{};
}

inline Error os_symlink(const std::string& oldname,
                        const std::string& newname) {
    if (::symlink(oldname.c_str(), newname.c_str()) != 0) {
        return os_error("symlink", newname, errno);
    }
    return Error{};
}

inline std::tuple<std::string, Error> os_readlink(const std::string& name) {
    std::vector<char> buf(256);
    while (true) {
        const ssize_t n =
            ::readlink(name.c_str(), buf.data(), buf.size());
        if (n < 0) {
            return std::make_tuple(std::string(),
                                   os_error("readlink", name, errno));
        }
        if (static_cast<std::size_t>(n) < buf.size()) {
            return std::make_tuple(std::string(buf.data(),
                                               static_cast<std::size_t>(n)),
                                   Error{});
        }
        buf.resize(buf.size() * 2);
    }
}

inline Error os_link(const std::string& oldname,
                     const std::string& newname) {
    if (::link(oldname.c_str(), newname.c_str()) != 0) {
        return os_error("link", newname, errno);
    }
    return Error{};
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
    std::vector<std::uint8_t> out;
    out.reserve(s.size() / 2);
    std::size_t i = 0;
    while (i + 1 < s.size()) {
        const int hi = nibble(s[i]);
        if (hi < 0) {
            return std::make_tuple(bytes_from_vector(std::move(out)),
                                   bad_byte(s[i]));
        }
        const int lo = nibble(s[i + 1]);
        if (lo < 0) {
            return std::make_tuple(bytes_from_vector(std::move(out)),
                                   bad_byte(s[i + 1]));
        }
        out.push_back(static_cast<std::uint8_t>((hi << 4) | lo));
        i += 2;
    }
    // go checks the lone trailing byte for validity before reporting the
    // length, and keeps the bytes decoded so far.
    if (s.size() % 2 == 1) {
        if (nibble(s[s.size() - 1]) < 0) {
            return std::make_tuple(bytes_from_vector(std::move(out)),
                                   bad_byte(s[s.size() - 1]));
        }
        return std::make_tuple(bytes_from_vector(std::move(out)),
            new_error("encoding/hex: odd length hex string"));
    }
    return std::make_tuple(bytes_from_vector(std::move(out)), Error{});
}

// Encode writes the lowercase hex form into dst and returns the byte count.
// go slices dst to the encoded length, so a short buffer panics through the
// same bounds check emitted indexing uses.
inline std::int64_t hex_encode_into(Slice<std::uint8_t> dst,
                                    const Slice<std::uint8_t>& src) {
    static const char* digits = "0123456789abcdef";
    const std::size_t need = src.len * 2;
    if (dst.len < need) {
        panic("runtime error: slice bounds out of range");
    }
    std::size_t i = 0;
    while (i < src.len) {
        const std::uint8_t b = src[i];
        dst[i * 2] = static_cast<std::uint8_t>(digits[b >> 4]);
        dst[i * 2 + 1] = static_cast<std::uint8_t>(digits[b & 0x0f]);
        i += 1;
    }
    return static_cast<std::int64_t>(need);
}

// Decode writes decoded bytes into dst. like go it does not bounds check dst
// first; the write itself panics when the buffer is too small.
inline std::tuple<std::int64_t, Error> hex_decode_into(
    Slice<std::uint8_t> dst, const Slice<std::uint8_t>& src) {
    const auto bad_byte = [](std::uint8_t c) {
        return new_error("encoding/hex: invalid byte: U+"
            + sprintf("%04X", static_cast<int>(c)) + " " + quote_rune(c));
    };
    const auto nibble = [](std::uint8_t c) -> int {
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
    std::size_t i = 0;
    while (i + 1 < src.len) {
        const int hi = nibble(src[i]);
        if (hi < 0) {
            return std::make_tuple(static_cast<std::int64_t>(i / 2),
                                   bad_byte(src[i]));
        }
        const int lo = nibble(src[i + 1]);
        if (lo < 0) {
            return std::make_tuple(static_cast<std::int64_t>(i / 2),
                                   bad_byte(src[i + 1]));
        }
        dst[i / 2] = static_cast<std::uint8_t>((hi << 4) | lo);
        i += 2;
    }
    if (src.len % 2 == 1) {
        if (nibble(src[src.len - 1]) < 0) {
            return std::make_tuple(static_cast<std::int64_t>(i / 2),
                                   bad_byte(src[src.len - 1]));
        }
        return std::make_tuple(static_cast<std::int64_t>(i / 2),
            new_error("encoding/hex: odd length hex string"));
    }
    return std::make_tuple(static_cast<std::int64_t>(src.len / 2), Error{});
}

// Dump formats data exactly like go's hex.Dump: eight hex offset digits, two
// spaces, sixteen byte columns with a gap after the eighth, the printable
// rendering, and a trailing newline per line.
inline std::string hex_dump(const Slice<std::uint8_t>& data) {
    static const char* digits = "0123456789abcdef";
    std::string out;
    std::size_t i = 0;
    while (i < data.len) {
        const std::size_t n = data.len - i < 16 ? data.len - i : 16;
        // the offset is eight lowercase hex digits, zero padded.
        std::size_t off = i;
        std::uint8_t digits8[8];
        int d = 7;
        while (d >= 0) {
            digits8[d] = static_cast<std::uint8_t>(off & 0x0f);
            off >>= 4;
            d -= 1;
        }
        d = 0;
        while (d < 8) {
            out.push_back(digits[digits8[d]]);
            d += 1;
        }
        out += "  ";
        std::size_t j = 0;
        while (j < n) {
            if (j == 8) {
                out.push_back(' ');
            }
            const std::uint8_t b = data[i + j];
            out.push_back(digits[b >> 4]);
            out.push_back(digits[b & 0x0f]);
            out.push_back(' ');
            j += 1;
        }
        if (n < 16) {
            std::size_t pad = (16 - n) * 3;
            while (pad > 0) {
                out.push_back(' ');
                pad -= 1;
            }
            if (n < 8) {
                out.push_back(' ');
            }
        }
        out += " |";
        j = 0;
        while (j < n) {
            const std::uint8_t b = data[i + j];
            out.push_back((b >= 0x20 && b <= 0x7e)
                ? static_cast<char>(b) : '.');
            j += 1;
        }
        out += "|\n";
        i += 16;
    }
    return out;
}

// encoding/base64 now lives in gocpp_base64.hpp, which models the Encoding
// value so the package level encodings, NewEncoding, WithPadding, and Strict
// all share one implementation.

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

// the variable length integer encodings follow go's encoding/binary step for
// step, including the negative n returned by Uvarint on overflow or truncation.
inline std::int64_t binary_put_uvarint(Slice<std::uint8_t> buf,
                                       std::uint64_t x) {
    std::int64_t i = 0;
    while (x >= 0x80) {
        buf[i] = static_cast<std::uint8_t>(x | 0x80);
        x >>= 7;
        i += 1;
    }
    buf[i] = static_cast<std::uint8_t>(x);
    return i + 1;
}

inline std::int64_t binary_put_varint(Slice<std::uint8_t> buf,
                                      std::int64_t x) {
    std::uint64_t ux = static_cast<std::uint64_t>(x) << 1;
    if (x < 0) {
        ux = ~ux;
    }
    return binary_put_uvarint(buf, ux);
}

inline std::tuple<std::uint64_t, std::int64_t> binary_uvarint(
    const Slice<std::uint8_t>& buf) {
    std::uint64_t x = 0;
    unsigned s = 0;
    std::int64_t i = 0;
    while (i < static_cast<std::int64_t>(buf.len)) {
        const std::uint8_t b = buf[i];
        if (i == 10) {
            return std::make_tuple(std::uint64_t(0), -(i + 1));
        }
        if (b < 0x80) {
            if (i == 9 && b > 1) {
                return std::make_tuple(std::uint64_t(0), -(i + 1));
            }
            return std::make_tuple(x | (static_cast<std::uint64_t>(b) << s),
                                   i + 1);
        }
        x |= static_cast<std::uint64_t>(b & 0x7f) << s;
        s += 7;
        i += 1;
    }
    return std::make_tuple(std::uint64_t(0), std::int64_t(0));
}

inline std::tuple<std::int64_t, std::int64_t> binary_varint(
    const Slice<std::uint8_t>& buf) {
    auto [ux, n] = binary_uvarint(buf);
    std::int64_t x = static_cast<std::int64_t>(ux >> 1);
    if ((ux & 1) != 0) {
        x = ~x;
    }
    return std::make_tuple(x, n);
}

inline Slice<std::uint8_t> binary_append_uvarint(
    const Slice<std::uint8_t>& buf, std::uint64_t x) {
    std::uint8_t tmp[10];
    std::int64_t n = 0;
    while (x >= 0x80) {
        tmp[n] = static_cast<std::uint8_t>(x | 0x80);
        x >>= 7;
        n += 1;
    }
    tmp[n] = static_cast<std::uint8_t>(x);
    n += 1;
    Slice<std::uint8_t> out = buf;
    std::int64_t i = 0;
    while (i < n) {
        out = append(out, tmp[i]);
        i += 1;
    }
    return out;
}

inline Slice<std::uint8_t> binary_append_varint(
    const Slice<std::uint8_t>& buf, std::int64_t x) {
    std::uint64_t ux = static_cast<std::uint64_t>(x) << 1;
    if (x < 0) {
        ux = ~ux;
    }
    return binary_append_uvarint(buf, ux);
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
    // port of the unix branch of go's Dir: walk back to the separator that
    // follows the last element, then clean everything through it.
    std::int64_t i = static_cast<std::int64_t>(path.size()) - 1;
    while (i >= 0 && path[static_cast<std::size_t>(i)] != '/') {
        i -= 1;
    }
    if (i < 0) {
        return ".";
    }
    return filepath_clean(path.substr(0, static_cast<std::size_t>(i + 1)));
}

inline std::string filepath_ext(const std::string& path) {
    // go looks for the final dot before the final separator, not in the
    // cleaned base, so a trailing separator never contributes an extension.
    std::int64_t i = static_cast<std::int64_t>(path.size()) - 1;
    while (i >= 0 && path[static_cast<std::size_t>(i)] != '/') {
        if (path[static_cast<std::size_t>(i)] == '.') {
            return path.substr(static_cast<std::size_t>(i));
        }
        i -= 1;
    }
    return "";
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

inline bool filepath_is_abs(const std::string& p) {
    return !p.empty() && p[0] == '/';
}

// the host platform is unix, so there is no volume prefix and the slash
// conversion helpers are the identity.
inline std::string filepath_volume_name(const std::string&) { return ""; }
inline std::string filepath_to_slash(const std::string& p) { return p; }
inline std::string filepath_from_slash(const std::string& p) { return p; }

inline bool filepath_has_prefix(const std::string& p,
                                const std::string& prefix) {
    return p.size() >= prefix.size()
        && p.compare(0, prefix.size(), prefix) == 0;
}

inline Error filepath_bad_pattern() {
    Error e;
    e.nil = false;
    e.msg = "syntax error in pattern";
    e.ident = -31;
    return e;
}

// scan_chunk splits a glob pattern into a run of leading stars and the next
// literal/class chunk, exactly as go's scanChunk does.
inline void filepath_scan_chunk(const std::string& pattern, std::size_t& pos,
                                bool& star, std::string& chunk) {
    star = false;
    while (pos < pattern.size() && pattern[pos] == '*') {
        pos += 1;
        star = true;
    }
    bool inrange = false;
    std::size_t i = pos;
    while (i < pattern.size()) {
        const char c = pattern[i];
        if (c == '\\') {
            if (i + 1 < pattern.size()) {
                i += 1;
            }
        } else if (c == '[') {
            inrange = true;
        } else if (c == ']') {
            inrange = false;
        } else if (c == '*') {
            if (!inrange) {
                break;
            }
        }
        i += 1;
    }
    chunk = pattern.substr(pos, i - pos);
    pos = i;
}

// get_esc reads one (optionally escaped) rune from a character class.
inline bool filepath_get_esc(const std::string& chunk, std::size_t& pos,
                             std::int64_t& r, Error& err) {
    err = Error{};
    if (pos >= chunk.size() || chunk[pos] == '-' || chunk[pos] == ']') {
        err = filepath_bad_pattern();
        return false;
    }
    if (chunk[pos] == '\\') {
        pos += 1;
        if (pos >= chunk.size()) {
            err = filepath_bad_pattern();
            return false;
        }
    }
    std::int64_t cp = 0;
    std::size_t n = decode_rune(chunk, pos, cp);
    if (n == 0) {
        n = 1;
    }
    if (cp == 0xFFFD && n == 1) {
        err = filepath_bad_pattern();
    }
    pos += n;
    if (pos >= chunk.size()) {
        err = filepath_bad_pattern();
    }
    r = cp;
    return err.is_nil();
}

// match_chunk matches one pattern chunk against the front of s. rest receives
// the unconsumed suffix. the chunk is still validated when the match has
// already failed, so a malformed pattern always reports its error.
inline bool filepath_match_chunk(const std::string& chunk,
                                 const std::string& s_in, std::string& rest,
                                 bool& ok, Error& err) {
    err = Error{};
    ok = false;
    std::size_t cpos = 0;
    std::size_t spos = 0;
    bool failed = false;
    while (cpos < chunk.size()) {
        if (!failed && spos >= s_in.size()) {
            failed = true;
        }
        const char c = chunk[cpos];
        if (c == '[') {
            std::int64_t r = 0;
            if (!failed) {
                std::size_t n = decode_rune(s_in, spos, r);
                if (n == 0) {
                    n = 1;
                }
                spos += n;
            }
            cpos += 1;
            bool negated = false;
            if (cpos < chunk.size() && chunk[cpos] == '^') {
                negated = true;
                cpos += 1;
            }
            bool match = false;
            int nrange = 0;
            while (true) {
                if (cpos < chunk.size() && chunk[cpos] == ']' && nrange > 0) {
                    cpos += 1;
                    break;
                }
                std::int64_t lo = 0;
                Error e1{};
                if (!filepath_get_esc(chunk, cpos, lo, e1)) {
                    err = e1;
                    return false;
                }
                std::int64_t hi = lo;
                if (cpos < chunk.size() && chunk[cpos] == '-') {
                    cpos += 1;
                    Error e2{};
                    if (!filepath_get_esc(chunk, cpos, hi, e2)) {
                        err = e2;
                        return false;
                    }
                }
                if (lo <= r && r <= hi) {
                    match = true;
                }
                nrange += 1;
            }
            if (match == negated) {
                failed = true;
            }
        } else if (c == '?') {
            if (!failed) {
                if (s_in[spos] == '/') {
                    failed = true;
                }
                std::int64_t cp = 0;
                std::size_t n = decode_rune(s_in, spos, cp);
                if (n == 0) {
                    n = 1;
                }
                spos += n;
            }
            cpos += 1;
        } else if (c == '\\') {
            cpos += 1;
            if (cpos >= chunk.size()) {
                err = filepath_bad_pattern();
                return false;
            }
            if (!failed) {
                if (chunk[cpos] != s_in[spos]) {
                    failed = true;
                }
                spos += 1;
            }
            cpos += 1;
        } else {
            if (!failed) {
                if (chunk[cpos] != s_in[spos]) {
                    failed = true;
                }
                spos += 1;
            }
            cpos += 1;
        }
    }
    if (failed) {
        return false;
    }
    rest = s_in.substr(spos);
    ok = true;
    return true;
}

// Match reports whether name matches the shell pattern. a star never crosses a
// separator, a class may be negated with ^, and a backslash escapes the next
// byte. malformed patterns return "syntax error in pattern".
inline std::tuple<bool, Error> filepath_match(const std::string& pattern,
                                              const std::string& name_in) {
    std::string name = name_in;
    std::size_t ppos = 0;
    while (ppos < pattern.size()) {
        bool star = false;
        std::string chunk;
        filepath_scan_chunk(pattern, ppos, star, chunk);
        if (star && chunk.empty()) {
            return std::make_tuple(name.find('/') == std::string::npos,
                                   Error{});
        }
        std::string rest;
        bool ok = false;
        Error err{};
        filepath_match_chunk(chunk, name, rest, ok, err);
        if (ok && (rest.empty() || ppos < pattern.size())) {
            name = rest;
            continue;
        }
        if (!err.is_nil()) {
            return std::make_tuple(false, err);
        }
        if (star) {
            bool advanced = false;
            std::size_t i = 0;
            while (i < name.size() && name[i] != '/') {
                std::string sub;
                bool ok2 = false;
                Error err2{};
                filepath_match_chunk(chunk, name.substr(i + 1), sub, ok2,
                                     err2);
                if (ok2) {
                    if (ppos >= pattern.size() && !sub.empty()) {
                        i += 1;
                        continue;
                    }
                    name = sub;
                    advanced = true;
                    break;
                }
                if (!err2.is_nil()) {
                    return std::make_tuple(false, err2);
                }
                i += 1;
            }
            if (advanced) {
                continue;
            }
        }
        // the match failed; still validate the rest of the pattern.
        while (ppos < pattern.size()) {
            bool s2 = false;
            std::string c2;
            filepath_scan_chunk(pattern, ppos, s2, c2);
            std::string r2;
            bool o2 = false;
            Error e2{};
            filepath_match_chunk(c2, "", r2, o2, e2);
            if (!e2.is_nil()) {
                return std::make_tuple(false, e2);
            }
        }
        return std::make_tuple(false, Error{});
    }
    return std::make_tuple(name.empty(), Error{});
}

inline bool filepath_has_meta(const std::string& path) {
    return path.find_first_of("*?[\\") != std::string::npos;
}

inline std::string filepath_clean_glob_path(const std::string& path) {
    if (path.empty()) {
        return ".";
    }
    if (path == "/") {
        return path;
    }
    return path.substr(0, path.size() - 1);
}

// glob_dir lists dir and appends every entry matching pattern. I/O errors are
// ignored, exactly like go's glob helper.
inline Error filepath_glob_dir(const std::string& dir,
                               const std::string& pattern,
                               std::vector<std::string>& out) {
    struct stat st;
    if (::stat(dir.c_str(), &st) != 0 || !S_ISDIR(st.st_mode)) {
        return Error{};
    }
    auto [entries, read_err] = os_read_dir(dir);
    if (!read_err.is_nil()) {
        return Error{};
    }
    std::size_t i = 0;
    while (i < entries.len) {
        bool matched = false;
        Error me{};
        std::tie(matched, me) = filepath_match(pattern, entries[i].name);
        if (!me.is_nil()) {
            return me;
        }
        if (matched) {
            out.push_back(filepath_clean(dir + "/" + entries[i].name));
        }
        i += 1;
    }
    return Error{};
}

inline std::tuple<Slice<std::string>, Error> filepath_glob_with(
    const std::string& pattern, int depth) {
    // guard against a deeply nested pattern exhausting the stack.
    if (depth == 10000) {
        return std::make_tuple(Slice<std::string>(), filepath_bad_pattern());
    }
    bool valid = false;
    Error verr{};
    std::tie(valid, verr) = filepath_match(pattern, "");
    if (!verr.is_nil()) {
        return std::make_tuple(Slice<std::string>(), verr);
    }
    if (!filepath_has_meta(pattern)) {
        struct stat st;
        if (::lstat(pattern.c_str(), &st) != 0) {
            return std::make_tuple(Slice<std::string>(), Error{});
        }
        auto buf = std::make_shared<std::vector<std::string>>();
        buf->push_back(pattern);
        return std::make_tuple(Slice<std::string>(buf, 0, 1, 1), Error{});
    }
    auto [dir, file] = filepath_split(pattern);
    dir = filepath_clean_glob_path(dir);
    std::vector<std::string> out;
    if (!filepath_has_meta(dir)) {
        Error err = filepath_glob_dir(dir, file, out);
        if (!err.is_nil()) {
            return std::make_tuple(Slice<std::string>(), err);
        }
    } else {
        if (dir == pattern) {
            return std::make_tuple(Slice<std::string>(),
                                   filepath_bad_pattern());
        }
        auto [sub, serr] = filepath_glob_with(dir, depth + 1);
        if (!serr.is_nil()) {
            return std::make_tuple(Slice<std::string>(), serr);
        }
        std::size_t i = 0;
        while (i < sub.len) {
            Error err = filepath_glob_dir(sub[i], file, out);
            if (!err.is_nil()) {
                return std::make_tuple(Slice<std::string>(), err);
            }
            i += 1;
        }
    }
    auto buf = std::make_shared<std::vector<std::string>>(std::move(out));
    return std::make_tuple(
        Slice<std::string>(buf, 0, buf->size(), buf->size()), Error{});
}

inline std::tuple<Slice<std::string>, Error> filepath_glob(
    const std::string& pattern) {
    return filepath_glob_with(pattern, 0);
}

// Rel returns a relative path from basepath to targpath, or the same error go
// reports when one is absolute and the other is not.
inline std::tuple<std::string, Error> filepath_rel(
    const std::string& basepath, const std::string& targpath) {
    std::string base = filepath_clean(basepath);
    std::string targ = filepath_clean(targpath);
    if (targ == base) {
        return std::make_tuple(std::string("."), Error{});
    }
    if (base == ".") {
        base = "";
    }
    const bool base_slashed = !base.empty() && base[0] == '/';
    const bool targ_slashed = !targ.empty() && targ[0] == '/';
    if (base_slashed != targ_slashed) {
        return std::make_tuple(std::string(), new_error("Rel: can't make "
            + targpath + " relative to " + basepath));
    }
    const std::size_t bl = base.size();
    const std::size_t tl = targ.size();
    std::size_t b0 = 0;
    std::size_t bi = 0;
    std::size_t t0 = 0;
    std::size_t ti = 0;
    while (true) {
        while (bi < bl && base[bi] != '/') {
            bi += 1;
        }
        while (ti < tl && targ[ti] != '/') {
            ti += 1;
        }
        if (targ.substr(t0, ti - t0) != base.substr(b0, bi - b0)) {
            break;
        }
        if (bi < bl) {
            bi += 1;
        }
        if (ti < tl) {
            ti += 1;
        }
        b0 = bi;
        t0 = ti;
    }
    if (base.substr(b0, bi - b0) == "..") {
        return std::make_tuple(std::string(), new_error("Rel: can't make "
            + targpath + " relative to " + basepath));
    }
    if (b0 != bl) {
        int seps = 0;
        std::size_t i = b0;
        while (i < bl) {
            if (base[i] == '/') {
                seps += 1;
            }
            i += 1;
        }
        std::string out = "..";
        int k = 0;
        while (k < seps) {
            out += "/..";
            k += 1;
        }
        if (t0 != tl) {
            out += "/";
            out += targ.substr(t0);
        }
        return std::make_tuple(out, Error{});
    }
    return std::make_tuple(targ.substr(t0), Error{});
}

// EvalSymlinks resolves every symbolic link in path, walking one component at
// a time so a link in the middle of the path is honoured. it is a direct port
// of go's walkSymlinks for unix.
inline std::tuple<std::string, Error> filepath_eval_symlinks(
    const std::string& path_in) {
    std::string path = path_in;
    std::size_t vol_len = (!path.empty() && path[0] == '/') ? 1 : 0;
    std::string vol = path.substr(0, vol_len);
    std::string dest = vol;
    int links_walked = 0;
    std::size_t start = vol_len;
    std::size_t end = vol_len;
    while (start < path.size()) {
        while (start < path.size() && path[start] == '/') {
            start += 1;
        }
        end = start;
        while (end < path.size() && path[end] != '/') {
            end += 1;
        }
        if (end == start) {
            break;
        }
        const std::string comp = path.substr(start, end - start);
        if (comp == ".") {
            start = end;
            continue;
        }
        if (comp == "..") {
            std::ptrdiff_t r = static_cast<std::ptrdiff_t>(dest.size()) - 1;
            for (; r >= static_cast<std::ptrdiff_t>(vol_len); r -= 1) {
                if (dest[static_cast<std::size_t>(r)] == '/') {
                    break;
                }
            }
            if (r < static_cast<std::ptrdiff_t>(vol_len)
                || dest.substr(static_cast<std::size_t>(r) + 1) == "..") {
                if (dest.size() > vol_len) {
                    dest += "/";
                }
                dest += "..";
            } else {
                dest = dest.substr(0, static_cast<std::size_t>(r));
            }
            start = end;
            continue;
        }
        if (dest.size() > vol_len && dest.back() != '/') {
            dest += "/";
        }
        dest += comp;
        struct stat st;
        if (::lstat(dest.c_str(), &st) != 0) {
            return std::make_tuple(std::string(),
                                   os_error("lstat", dest, errno));
        }
        if (!S_ISLNK(st.st_mode)) {
            if (!S_ISDIR(st.st_mode) && end < path.size()) {
                return std::make_tuple(std::string(),
                                       new_error("not a directory"));
            }
            start = end;
            continue;
        }
        links_walked += 1;
        if (links_walked > 255) {
            return std::make_tuple(std::string(),
                                   new_error("EvalSymlinks: too many links"));
        }
        std::vector<char> link_buf(4096);
        const ssize_t n = ::readlink(dest.c_str(), link_buf.data(),
                                     link_buf.size());
        if (n < 0) {
            return std::make_tuple(std::string(),
                                   os_error("readlink", dest, errno));
        }
        const std::string link(link_buf.data(), static_cast<std::size_t>(n));
        path = link + path.substr(end);
        if (!link.empty() && link[0] == '/') {
            dest = "/";
            end = 1;
            vol = "/";
            vol_len = 1;
        } else {
            std::ptrdiff_t r = static_cast<std::ptrdiff_t>(dest.size()) - 1;
            for (; r >= static_cast<std::ptrdiff_t>(vol_len); r -= 1) {
                if (dest[static_cast<std::size_t>(r)] == '/') {
                    break;
                }
            }
            if (r < static_cast<std::ptrdiff_t>(vol_len)) {
                dest = vol;
            } else {
                dest = dest.substr(0, static_cast<std::size_t>(r));
            }
            end = 0;
        }
        start = end;
    }
    return std::make_tuple(filepath_clean(dest), Error{});
}

// path package uses the same slash-only lexer as filepath on the host platform.
inline std::string path_clean(const std::string& p) { return filepath_clean(p); }
inline std::string path_base(const std::string& p) { return filepath_base(p); }
inline std::string path_dir(const std::string& p) { return filepath_dir(p); }
inline std::string path_ext(const std::string& p) { return filepath_ext(p); }

inline std::string path_join(const Slice<std::string>& parts) {
    return filepath_join(parts);
}

// path.Split splits after the final slash, which matches filepath on unix.
inline std::tuple<std::string, std::string> path_split(const std::string& p) {
    return filepath_split(p);
}

inline bool path_is_abs(const std::string& p) {
    return filepath_is_abs(p);
}

// path.ErrBadPattern is a distinct sentinel from filepath.ErrBadPattern, so it
// carries its own identity for errors.Is.
inline Error path_err_bad_pattern() {
    Error e;
    e.nil = false;
    e.msg = "syntax error in pattern";
    e.ident = -30;
    return e;
}

inline std::tuple<bool, Error> path_match(const std::string& pattern,
                                          const std::string& name) {
    const std::tuple<bool, Error> got = filepath_match(pattern, name);
    if (std::get<1>(got).nil) {
        return got;
    }
    return std::make_tuple(false, path_err_bad_pattern());
}

// unicode/utf8 package lives in gocpp_unicode.hpp, included at the end of
// this file, so the table-driven decoder is shared with unicode/utf16.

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
    errno = 0;
    const double value = std::strtod(begin, &end);
    if (end != begin + s.size()) {
        return std::make_tuple(0.0, new_error(
            "strconv.ParseFloat: parsing " + quote_bytes(s)
            + ": invalid syntax"));
    }
    if (errno == ERANGE) {
        // go reports overflow and underflow as ErrRange with the saturated
        // value, which flag turns into "value out of range".
        return std::make_tuple(value, new_error(
            "strconv.ParseFloat: parsing " + quote_bytes(s)
            + ": value out of range"));
    }
    if (bit_size == 32) {
        return std::make_tuple(static_cast<double>(static_cast<float>(value)),
                               Error{});
    }
    return std::make_tuple(value, Error{});
}

// --------------------------------------------------------- strconv extras

// the shortest decimal digits of a finite non-zero double, split into the
// significant digits and the decimal point position. 1.5 -> digits "15",
// dp 1; 0.00125 -> digits "125", dp -2.
struct StrconvFloatParts {
    std::string digits;
    std::int64_t dp = 0;
    bool neg = false;
};

template <typename F>
inline StrconvFloatParts strconv_float_parts_impl(F v) {
    StrconvFloatParts p;
    char buf[64];
    const auto res = std::to_chars(buf, buf + sizeof(buf), v);
    std::string s(buf, res.ptr);
    if (!s.empty() && s[0] == '-') {
        p.neg = true;
        s.erase(s.begin());
    }
    std::string mant = s;
    std::int64_t exp = 0;
    const std::size_t eat = s.find('e');
    if (eat != std::string::npos) {
        mant = s.substr(0, eat);
        std::string ex = s.substr(eat + 1);
        bool eneg = false;
        if (!ex.empty() && (ex[0] == '+' || ex[0] == '-')) {
            eneg = ex[0] == '-';
            ex.erase(ex.begin());
        }
        for (const char c : ex) {
            if (c >= '0' && c <= '9') {
                exp = exp * 10 + (c - '0');
            }
        }
        if (eneg) {
            exp = -exp;
        }
    }
    const std::size_t dot = mant.find('.');
    const std::string whole =
        dot == std::string::npos ? mant : mant.substr(0, dot);
    const std::string frac =
        dot == std::string::npos ? std::string() : mant.substr(dot + 1);
    p.digits = whole + frac;
    p.dp = static_cast<std::int64_t>(whole.size()) + exp;
    std::size_t lead = 0;
    while (lead < p.digits.size() && p.digits[lead] == '0') {
        lead += 1;
    }
    p.digits.erase(0, lead);
    p.dp -= static_cast<std::int64_t>(lead);
    while (p.digits.size() > 1 && p.digits.back() == '0') {
        p.digits.pop_back();
    }
    return p;
}

inline StrconvFloatParts strconv_float_parts(double v) {
    return strconv_float_parts_impl(v);
}

inline StrconvFloatParts strconv_float_parts(float v) {
    return strconv_float_parts_impl(v);
}

inline std::string strconv_exp_text(std::int64_t exp) {
    std::string out = exp < 0 ? "-" : "+";
    const std::uint64_t mag = exp < 0
        ? static_cast<std::uint64_t>(-(exp + 1)) + 1
        : static_cast<std::uint64_t>(exp);
    std::string digits = strconv_format_uint(mag, 10);
    if (digits.size() < 2) {
        digits.insert(digits.begin(), '0');
    }
    return out + digits;
}

template <typename F>
inline std::string strconv_shortest_typed(F v, char form) {
    if (v == static_cast<F>(0)) {
        const bool neg = std::signbit(v);
        if (form == 'f' || form == 'g' || form == 'G') {
            return neg ? "-0" : "0";
        }
        return std::string(neg ? "-0" : "0") + "e+00";
    }
    if (form == 'g' || form == 'G') {
        std::string out = format_shortest(v);
        if (form == 'G') {
            for (char& c : out) {
                if (c == 'e') {
                    c = 'E';
                }
            }
        }
        return out;
    }
    const StrconvFloatParts p = strconv_float_parts(v);
    if (form == 'f') {
        return fixed_from_parts(p.digits, p.dp, p.neg);
    }
    std::string out = p.neg ? "-" : "";
    out += p.digits.substr(0, 1);
    if (p.digits.size() > 1) {
        out += '.';
        out += p.digits.substr(1);
    }
    out += form == 'E' ? 'E' : 'e';
    out += strconv_exp_text(p.dp - 1);
    return out;
}

inline std::string strconv_float_prec(double v, char form, std::int64_t prec) {
    std::int64_t safe_prec = prec;
    if (safe_prec < 0) {
        safe_prec = 0;
    }
    // cap precision to keep formatting and allocation bounded.
    const std::int64_t cap = 1000000;
    if (safe_prec > cap) {
        safe_prec = cap;
    }
    const int width = static_cast<int>(safe_prec);
    std::vector<char> buf(static_cast<std::size_t>(width) + 400);
    for (;;) {
        int n = 0;
        if (form == 'f') {
            n = std::snprintf(buf.data(), buf.size(), "%.*f", width, v);
        } else if (form == 'e') {
            n = std::snprintf(buf.data(), buf.size(), "%.*e", width, v);
        } else if (form == 'E') {
            n = std::snprintf(buf.data(), buf.size(), "%.*E", width, v);
        } else if (form == 'g') {
            n = std::snprintf(buf.data(), buf.size(), "%.*g", width, v);
        } else {
            n = std::snprintf(buf.data(), buf.size(), "%.*G", width, v);
        }
        if (n < 0) {
            return "0";
        }
        if (static_cast<std::size_t>(n) < buf.size()) {
            return std::string(buf.data(), static_cast<std::size_t>(n));
        }
        buf.resize(static_cast<std::size_t>(n) + 1);
    }
}

inline std::string strconv_format_float(double v, std::int64_t fmt,
                                        std::int64_t prec,
                                        std::int64_t bit_size) {
    const char form = static_cast<char>(fmt);
    if (form != 'f' && form != 'e' && form != 'E' && form != 'g'
        && form != 'G') {
        panic(std::string("strconv: illegal AppendFloat/FormatFloat fmt"));
    }
    if (bit_size == 32) {
        const float narrowed = static_cast<float>(v);
        if (std::isnan(narrowed)) {
            return "NaN";
        }
        if (std::isinf(narrowed)) {
            return narrowed < 0 ? "-Inf" : "+Inf";
        }
        if (prec < 0) {
            return strconv_shortest_typed(narrowed, form);
        }
        return strconv_float_prec(static_cast<double>(narrowed), form, prec);
    }
    if (std::isnan(v)) {
        return "NaN";
    }
    if (std::isinf(v)) {
        return v < 0 ? "-Inf" : "+Inf";
    }
    if (prec < 0) {
        return strconv_shortest_typed(v, form);
    }
    return strconv_float_prec(v, form, prec);
}

// append_text grows a byte slice once and copies the text into it.
inline Slice<std::uint8_t> strconv_append_text(const Slice<std::uint8_t>& dst,
                                               const std::string& s) {
    Slice<std::uint8_t> out = dst;
    slice_grow(out, s.size());
    if (!s.empty()) {
        std::memcpy(out.buf->data() + out.off + out.len, s.data(), s.size());
    }
    out.len += s.size();
    return out;
}

inline Slice<std::uint8_t> strconv_append_int(const Slice<std::uint8_t>& dst,
                                              std::int64_t v,
                                              std::int64_t base) {
    return strconv_append_text(dst, strconv_format_int(v, base));
}

inline Slice<std::uint8_t> strconv_append_uint(const Slice<std::uint8_t>& dst,
                                               std::uint64_t v,
                                               std::int64_t base) {
    return strconv_append_text(dst, strconv_format_uint(v, base));
}

inline Slice<std::uint8_t> strconv_append_bool(const Slice<std::uint8_t>& dst,
                                               bool v) {
    return strconv_append_text(dst, strconv_format_bool(v));
}

inline Slice<std::uint8_t> strconv_append_float(const Slice<std::uint8_t>& dst,
                                                double v, std::int64_t fmt,
                                                std::int64_t prec,
                                                std::int64_t bit_size) {
    return strconv_append_text(dst,
                               strconv_format_float(v, fmt, prec, bit_size));
}

inline std::string quote_to_ascii(const std::string& s) {
    std::string out = "\"";
    std::size_t i = 0;
    while (i < s.size()) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c == '"') {
            out += "\\\"";
            i += 1;
        } else if (c == '\\') {
            out += "\\\\";
            i += 1;
        } else if (c == '\a') {
            out += "\\a";
            i += 1;
        } else if (c == '\b') {
            out += "\\b";
            i += 1;
        } else if (c == '\f') {
            out += "\\f";
            i += 1;
        } else if (c == '\n') {
            out += "\\n";
            i += 1;
        } else if (c == '\r') {
            out += "\\r";
            i += 1;
        } else if (c == '\t') {
            out += "\\t";
            i += 1;
        } else if (c == '\v') {
            out += "\\v";
            i += 1;
        } else if (c < 0x20 || c == 0x7f) {
            out += "\\x";
            out += hex_digit((c >> 4) & 0xf, false);
            out += hex_digit(c & 0xf, false);
            i += 1;
        } else if (c < 0x80) {
            out.push_back(static_cast<char>(c));
            i += 1;
        } else {
            std::int64_t cp = 0;
            const std::size_t width = decode_rune(s, i, cp);
            if (width == 0) {
                out += "\\x";
                out += hex_digit((c >> 4) & 0xf, false);
                out += hex_digit(c & 0xf, false);
                i += 1;
            } else if (cp < 0x10000) {
                out += "\\u";
                int shift = 12;
                while (shift >= 0) {
                    out += hex_digit(
                        (static_cast<unsigned>(cp) >> shift) & 0xf, false);
                    shift -= 4;
                }
                i += width;
            } else {
                out += "\\U";
                int shift = 28;
                while (shift >= 0) {
                    out += hex_digit(
                        (static_cast<unsigned>(cp) >> shift) & 0xf, false);
                    shift -= 4;
                }
                i += width;
            }
        }
    }
    out += "\"";
    return out;
}

inline std::string quote_rune_to_ascii(std::int64_t cp) {
    std::string out = "'";
    if (cp == '\'') {
        out += "\\'";
    } else if (cp == '\\') {
        out += "\\\\";
    } else if (cp == '\a') {
        out += "\\a";
    } else if (cp == '\b') {
        out += "\\b";
    } else if (cp == '\f') {
        out += "\\f";
    } else if (cp == '\n') {
        out += "\\n";
    } else if (cp == '\r') {
        out += "\\r";
    } else if (cp == '\t') {
        out += "\\t";
    } else if (cp == '\v') {
        out += "\\v";
    } else if (cp >= 0x20 && cp < 0x7f) {
        out.push_back(static_cast<char>(cp));
    } else if (cp >= 0 && (cp < 0x20 || cp == 0x7f)) {
        out += "\\x";
        out += hex_digit((static_cast<unsigned>(cp) >> 4) & 0xf, false);
        out += hex_digit(static_cast<unsigned>(cp) & 0xf, false);
    } else if (cp >= 0 && cp < 0x10000) {
        out += "\\u";
        int shift = 12;
        while (shift >= 0) {
            out += hex_digit((static_cast<unsigned>(cp) >> shift) & 0xf, false);
            shift -= 4;
        }
    } else {
        std::int64_t fixed = cp;
        if (fixed < 0 || fixed > 0x10ffff
            || (fixed >= 0xd800 && fixed <= 0xdfff)) {
            fixed = 0xfffd;
        }
        out += "\\U";
        int shift = 28;
        while (shift >= 0) {
            out += hex_digit((static_cast<unsigned>(fixed) >> shift) & 0xf,
                             false);
            shift -= 4;
        }
    }
    out += "'";
    return out;
}

// the printable tables live in gocpp.hpp so fmt %q can share them.
inline bool strconv_is_graphic(std::int64_t cp) {
    return is_graphic_rune(cp);
}

inline bool strconv_is_print(std::int64_t cp) {
    return is_print_rune(cp);
}

inline bool strconv_can_backquote(const std::string& s) {
    std::size_t i = 0;
    while (i < s.size()) {
        std::int64_t cp = 0;
        const std::size_t width = decode_rune(s, i, cp);
        if (width == 0) {
            return false;
        }
        if (width > 1) {
            if (cp == 0xfeff) {
                return false;
            }
            i += width;
            continue;
        }
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if ((c < ' ' && c != '\t') || c == '`' || c == 0x7f) {
            return false;
        }
        i += 1;
    }
    return true;
}

inline Error strconv_err_syntax() {
    return new_error(std::string("invalid syntax"));
}

inline int strconv_hex_value(char c) {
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

// unquote decodes a go string or rune literal. the result is a byte string;
// \x and octal escapes append their raw byte, while \u and \U encode utf-8,
// matching strconv.Unquote.
inline std::tuple<std::string, Error> strconv_unquote(const std::string& s) {
    if (s.size() < 2) {
        return std::make_tuple(std::string(), strconv_err_syntax());
    }
    const char quote = s[0];
    if (quote == '`') {
        if (s.back() != '`') {
            return std::make_tuple(std::string(), strconv_err_syntax());
        }
        const std::string body = s.substr(1, s.size() - 2);
        if (body.find('`') != std::string::npos) {
            return std::make_tuple(std::string(), strconv_err_syntax());
        }
        // carriage returns are discarded from raw strings, as the go spec
        // requires for raw string literals.
        std::string cleaned;
        cleaned.reserve(body.size());
        std::size_t k = 0;
        while (k < body.size()) {
            if (body[k] != '\r') {
                cleaned.push_back(body[k]);
            }
            k += 1;
        }
        return std::make_tuple(cleaned, Error{});
    }
    if (quote != '"' && quote != '\'') {
        return std::make_tuple(std::string(), strconv_err_syntax());
    }
    if (s.back() != quote) {
        return std::make_tuple(std::string(), strconv_err_syntax());
    }
    const std::string body = s.substr(1, s.size() - 2);
    if (body.find('\n') != std::string::npos) {
        return std::make_tuple(std::string(), strconv_err_syntax());
    }
    std::string out;
    std::size_t i = 0;
    bool any = false;
    while (i < body.size()) {
        if (body[i] != '\\') {
            std::int64_t cp = 0;
            const std::size_t width = decode_rune(body, i, cp);
            if (width == 0) {
                return std::make_tuple(std::string(), strconv_err_syntax());
            }
            out.append(body, i, width);
            i += width;
            any = true;
            if (quote == '\'' && i != body.size()) {
                return std::make_tuple(std::string(), strconv_err_syntax());
            }
            continue;
        }
        i += 1;
        if (i >= body.size()) {
            return std::make_tuple(std::string(), strconv_err_syntax());
        }
        const char esc = body[i];
        i += 1;
        if (esc == 'a') {
            out.push_back('\a');
        } else if (esc == 'b') {
            out.push_back('\b');
        } else if (esc == 'f') {
            out.push_back('\f');
        } else if (esc == 'n') {
            out.push_back('\n');
        } else if (esc == 'r') {
            out.push_back('\r');
        } else if (esc == 't') {
            out.push_back('\t');
        } else if (esc == 'v') {
            out.push_back('\v');
        } else if (esc == '\\' || esc == '"' || esc == '\'') {
            out.push_back(esc);
        } else if (esc >= '0' && esc <= '7') {
            if (i + 2 > body.size()) {
                return std::make_tuple(std::string(), strconv_err_syntax());
            }
            int value = esc - '0';
            int k = 0;
            while (k < 2) {
                const char c = body[i + static_cast<std::size_t>(k)];
                if (c < '0' || c > '7') {
                    return std::make_tuple(std::string(),
                                           strconv_err_syntax());
                }
                value = value * 8 + (c - '0');
                k += 1;
            }
            i += 2;
            if (value > 255) {
                return std::make_tuple(std::string(), strconv_err_syntax());
            }
            out.push_back(static_cast<char>(value));
        } else if (esc == 'x') {
            if (i + 2 > body.size()) {
                return std::make_tuple(std::string(), strconv_err_syntax());
            }
            const int hi = strconv_hex_value(body[i]);
            const int lo = strconv_hex_value(body[i + 1]);
            if (hi < 0 || lo < 0) {
                return std::make_tuple(std::string(), strconv_err_syntax());
            }
            i += 2;
            out.push_back(static_cast<char>((hi << 4) | lo));
        } else if (esc == 'u' || esc == 'U') {
            const int need = esc == 'u' ? 4 : 8;
            if (i + static_cast<std::size_t>(need) > body.size()) {
                return std::make_tuple(std::string(), strconv_err_syntax());
            }
            std::int64_t value = 0;
            int k = 0;
            while (k < need) {
                const int d = strconv_hex_value(body[i + static_cast<std::size_t>(k)]);
                if (d < 0) {
                    return std::make_tuple(std::string(),
                                           strconv_err_syntax());
                }
                value = value * 16 + d;
                k += 1;
            }
            i += static_cast<std::size_t>(need);
            if (value > 0x10ffff
                || (value >= 0xd800 && value <= 0xdfff)) {
                return std::make_tuple(std::string(), strconv_err_syntax());
            }
            append_rune(out, value);
        } else {
            return std::make_tuple(std::string(), strconv_err_syntax());
        }
        any = true;
        if (quote == '\'' && i != body.size()) {
            return std::make_tuple(std::string(), strconv_err_syntax());
        }
    }
    if (!any && quote != '"') {
        return std::make_tuple(std::string(), strconv_err_syntax());
    }
    return std::make_tuple(out, Error{});
}

inline std::tuple<std::string, Error> strconv_quoted_prefix(
    const std::string& s) {
    if (s.empty()) {
        return std::make_tuple(std::string(), strconv_err_syntax());
    }
    const char quote = s[0];
    if (quote == '`') {
        const std::size_t end = s.find('`', 1);
        if (end == std::string::npos) {
            return std::make_tuple(std::string(), strconv_err_syntax());
        }
        return std::make_tuple(s.substr(0, end + 1), Error{});
    }
    if (quote != '"' && quote != '\'') {
        return std::make_tuple(std::string(), strconv_err_syntax());
    }
    std::size_t i = 1;
    while (i < s.size()) {
        if (s[i] == '\\') {
            i += 2;
            continue;
        }
        if (s[i] == quote) {
            return std::make_tuple(s.substr(0, i + 1), Error{});
        }
        i += 1;
    }
    return std::make_tuple(std::string(), strconv_err_syntax());
}

inline Slice<std::uint8_t> strconv_append_quote(const Slice<std::uint8_t>& dst,
                                                const std::string& s) {
    return strconv_append_text(dst, quote_bytes(s));
}

inline Slice<std::uint8_t> strconv_append_quote_to_ascii(
    const Slice<std::uint8_t>& dst, const std::string& s) {
    return strconv_append_text(dst, quote_to_ascii(s));
}

inline Slice<std::uint8_t> strconv_append_quote_rune(
    const Slice<std::uint8_t>& dst, std::int64_t cp) {
    return strconv_append_text(dst, quote_rune(cp));
}

inline Slice<std::uint8_t> strconv_append_quote_rune_to_ascii(
    const Slice<std::uint8_t>& dst, std::int64_t cp) {
    return strconv_append_text(dst, quote_rune_to_ascii(cp));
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

// math/rand lives in gocpp_rand.hpp: it is a direct port of go's lagged
// fibonacci generator, so NewSource(seed) reproduces go's stream exactly.

} // namespace gocpp

// mutable standard library containers and readers live in their own header so
// this file stays a readable bridge to the os and time layer.
#include "gocpp_containers.hpp"

// encoding/binary reads and writes fixed-size values over those streams.
#include "gocpp_binary.hpp"

// crypto/aes and the cipher block/stream modes build on the core types only.
#include "gocpp_aes.hpp"

// container/list builds on the dynamic Any value.
#include "gocpp_list.hpp"

// sync/atomic uses the same Any and panic support, so it comes last.
#include "gocpp_atomic.hpp"

// the log package builds on time, the in-memory writers, and the os handles.
#include "gocpp_log.hpp"

// the flag package builds on the os argument store and the scalar parsers.
#include "gocpp_flag.hpp"

// streaming hashes share the copyable hash.Hash record.
#include "gocpp_hash.hpp"

// compress/* inflates deflate streams and writes stored deflate blocks; it
// reuses the crc32 and adler32 helpers above.
#include "gocpp_compress.hpp"

// encoding/base64 keeps its alphabet and decode map in a value record.
#include "gocpp_base64.hpp"

// encoding/base32 and encoding/ascii85 are the m29 encoders. they build on the
// same Slice and Error types as base64.
#include "gocpp_base32.hpp"
#include "gocpp_ascii85.hpp"

// net/url builds on the string, slice, map, and error types above.
#include "gocpp_url.hpp"

// encoding/json turns values into a tree and back, driven by descriptors the
// compiler emits for each struct.
#include "gocpp_json.hpp"

// os/exec starts child processes and wires their standard streams.
#include "gocpp_exec.hpp"

// encoding/csv streams over the concrete readers and writers above.
#include "gocpp_csv.hpp"

// the generic slices and cmp helpers are pure templates over Slice<T>.
#include "gocpp_slices.hpp"

// maps clones, compares, and extracts keys and values from Map<K, V>.
#include "gocpp_maps.hpp"

// math/bits wraps the compiler builtins and __int128 arithmetic.
#include "gocpp_math.hpp"

// sort.Interface and container/heap drive user types through the dynamic
// interface dispatch layer.
#include "gocpp_sort.hpp"

// unicode/utf8 and unicode/utf16 are pure table-driven byte and rune
// transforms over the core slice type.
#include "gocpp_unicode.hpp"

// math/rand is a direct port of the reference lagged fibonacci generator, so
// NewSource(seed) reproduces go's stream exactly.
#include "gocpp_rand.hpp"

// math/rand/v2 is the PCG-DXSM and ChaCha8 generator set. it shares the
// ziggurat tables with math/rand, so it must be included after it.
#include "gocpp_rand_v2.hpp"

// io composition wrappers. they build on every concrete stream helper above,
// so they come last.
#include "gocpp_io.hpp"

// streaming base64 encoders and decoders build on the one-shot helpers and on
// the io callable adapters.
#include "gocpp_base64_stream.hpp"

// base32 and ascii85 streaming handles use the same io adapters.
#include "gocpp_base32_stream.hpp"
#include "gocpp_ascii85_stream.hpp"

// cipher stream readers and writers wrap a cipher.Stream around the io
// adapters, so they come after both the block ciphers and the io layer.
#include "gocpp_cipher_stream.hpp"

// time.Timer, time.Ticker and time.After are built on channels and GoTime, so
// they are included after the core time helpers.
#include "gocpp_time.hpp"

// context builds on timers for deadlines and on channels for Done, so it comes
// after the timer layer.
#include "gocpp_context.hpp"

// os/signal uses a self-pipe dispatcher and context cancellation, so it comes
// after both the context and channel layers.
#include "gocpp_signal.hpp"
