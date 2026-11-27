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

} // namespace gocpp
#include "std/strings/strings.hpp"
namespace gocpp {
} // namespace gocpp
#include "std/bytes/bytes.hpp"
namespace gocpp {

} // namespace gocpp
#include "std/os/os.hpp"
namespace gocpp {

} // namespace gocpp
#include "std/bufio/bufio.hpp"
namespace gocpp {


} // namespace gocpp
#include "std/io/io.hpp"
namespace gocpp {


} // namespace gocpp
#include "std/fmt/fmt.hpp"
namespace gocpp {


} // namespace gocpp
#include "std/unicode/unicode.hpp"
#include "std/encoding/hex/hex.hpp"
namespace gocpp {

// encoding/base64 now lives in gocpp_base64.hpp, which models the Encoding
// value so the package level encodings, NewEncoding, WithPadding, and Strict
// all share one implementation.


} // namespace gocpp
#include "std/crypto/sha256/sha256.hpp"
#include "std/crypto/md5/md5.hpp"
#include "std/hash/crc32/crc32.hpp"
namespace gocpp {


} // namespace gocpp
#include "std/path/filepath/filepath.hpp"
namespace gocpp {

} // namespace gocpp
#include "std/path/path.hpp"
namespace gocpp {

// unicode/utf8 package lives in gocpp_unicode.hpp, included at the end of
// this file, so the table-driven decoder is shared with unicode/utf16.

} // namespace gocpp
#include "std/strconv/strconv.hpp"
#include "std/sort/sort.hpp"
#include "std/encoding/binary/binary.hpp"
#include "gocpp_binary.hpp"

// mutable standard library containers and readers live in their own header.
#include "gocpp_containers.hpp"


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

// archive/tar over concrete readers/writers.
#include "gocpp_tar.hpp"

// extended standard library packages
#include "std/all.hpp"
