// slices: the go 1.21 generic slice helpers, written as c++ templates.
//
// every helper takes and returns gocpp::Slice<T>, so the emitted call site only
// names the function and lets c++ deduce T. the semantics follow the go source,
// including the in-place edits, the tail zeroing after Delete/Compact, and the
// exact panic messages.

#ifndef GOCPP_SLICES_HPP
#define GOCPP_SLICES_HPP

namespace gocpp {

template <typename T>
inline void slices_sort(Slice<T> s) {
    if (s.len < 2) {
        return;
    }
    std::sort(s.buf->begin() + static_cast<std::ptrdiff_t>(s.off),
              s.buf->begin() + static_cast<std::ptrdiff_t>(s.off + s.len));
}

template <typename T>
inline void slices_sort_stable(Slice<T> s) {
    if (s.len < 2) {
        return;
    }
    std::stable_sort(s.buf->begin() + static_cast<std::ptrdiff_t>(s.off),
                     s.buf->begin()
                         + static_cast<std::ptrdiff_t>(s.off + s.len));
}

template <typename T, typename F>
inline void slices_sort_func(Slice<T> s, const F& cmp) {
    if (s.len < 2) {
        return;
    }
    std::sort(s.buf->begin() + static_cast<std::ptrdiff_t>(s.off),
              s.buf->begin() + static_cast<std::ptrdiff_t>(s.off + s.len),
              [&cmp](const T& a, const T& b) { return cmp(a, b) < 0; });
}

template <typename T, typename F>
inline void slices_sort_stable_func(Slice<T> s, const F& cmp) {
    if (s.len < 2) {
        return;
    }
    std::stable_sort(
        s.buf->begin() + static_cast<std::ptrdiff_t>(s.off),
        s.buf->begin() + static_cast<std::ptrdiff_t>(s.off + s.len),
        [&cmp](const T& a, const T& b) { return cmp(a, b) < 0; });
}

template <typename T>
inline bool slices_is_sorted(const Slice<T>& s) {
    std::size_t i = 1;
    while (i < s.len) {
        if (s[i] < s[i - 1]) {
            return false;
        }
        i += 1;
    }
    return true;
}

template <typename T, typename F>
inline bool slices_is_sorted_func(const Slice<T>& s, const F& cmp) {
    std::size_t i = 1;
    while (i < s.len) {
        if (cmp(s[i], s[i - 1]) < 0) {
            return false;
        }
        i += 1;
    }
    return true;
}

// the target is taken as its own type so an untyped constant such as 8 can
// convert to the element type without breaking template deduction.
template <typename T, typename U>
inline std::tuple<std::int64_t, bool> slices_binary_search(
    const Slice<T>& s, const U& raw) {
    const T target = static_cast<T>(raw);
    std::size_t lo = 0;
    std::size_t hi = s.len;
    while (lo < hi) {
        const std::size_t mid = lo + (hi - lo) / 2;
        if (s[mid] < target) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    const bool found = lo < s.len && !(s[lo] < target) && !(target < s[lo]);
    return std::make_tuple(static_cast<std::int64_t>(lo), found);
}

template <typename T, typename U, typename F>
inline std::tuple<std::int64_t, bool> slices_binary_search_func(
    const Slice<T>& s, const U& raw, const F& cmp) {
    const T target = static_cast<T>(raw);
    std::size_t lo = 0;
    std::size_t hi = s.len;
    while (lo < hi) {
        const std::size_t mid = lo + (hi - lo) / 2;
        if (cmp(s[mid], target) < 0) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    const bool found = lo < s.len && cmp(s[lo], target) == 0;
    return std::make_tuple(static_cast<std::int64_t>(lo), found);
}

template <typename T, typename U>
inline std::int64_t slices_index(const Slice<T>& s, const U& raw) {
    const T target = static_cast<T>(raw);
    std::size_t i = 0;
    while (i < s.len) {
        if (s[i] == target) {
            return static_cast<std::int64_t>(i);
        }
        i += 1;
    }
    return -1;
}

template <typename T, typename U>
inline bool slices_contains(const Slice<T>& s, const U& target) {
    return slices_index<T, U>(s, target) >= 0;
}

template <typename T, typename F>
inline std::int64_t slices_index_func(const Slice<T>& s, const F& f) {
    std::size_t i = 0;
    while (i < s.len) {
        if (f(s[i])) {
            return static_cast<std::int64_t>(i);
        }
        i += 1;
    }
    return -1;
}

template <typename T, typename F>
inline bool slices_contains_func(const Slice<T>& s, const F& f) {
    return slices_index_func<T, F>(s, f) >= 0;
}

template <typename T>
inline bool slices_equal(const Slice<T>& a, const Slice<T>& b) {
    if (a.len != b.len) {
        return false;
    }
    std::size_t i = 0;
    while (i < a.len) {
        if (!(a[i] == b[i])) {
            return false;
        }
        i += 1;
    }
    return true;
}

template <typename T, typename F>
inline bool slices_equal_func(const Slice<T>& a, const Slice<T>& b,
                              const F& eq) {
    if (a.len != b.len) {
        return false;
    }
    std::size_t i = 0;
    while (i < a.len) {
        if (!eq(a[i], b[i])) {
            return false;
        }
        i += 1;
    }
    return true;
}

template <typename T>
inline std::int64_t slices_compare(const Slice<T>& a, const Slice<T>& b) {
    const std::size_t n = a.len < b.len ? a.len : b.len;
    std::size_t i = 0;
    while (i < n) {
        if (a[i] < b[i]) {
            return -1;
        }
        if (b[i] < a[i]) {
            return 1;
        }
        i += 1;
    }
    if (a.len < b.len) {
        return -1;
    }
    if (a.len > b.len) {
        return 1;
    }
    return 0;
}

template <typename T, typename F>
inline std::int64_t slices_compare_func(const Slice<T>& a, const Slice<T>& b,
                                        const F& cmp) {
    const std::size_t n = a.len < b.len ? a.len : b.len;
    std::size_t i = 0;
    while (i < n) {
        const std::int64_t c = cmp(a[i], b[i]);
        if (c != 0) {
            return c < 0 ? -1 : 1;
        }
        i += 1;
    }
    if (a.len < b.len) {
        return -1;
    }
    if (a.len > b.len) {
        return 1;
    }
    return 0;
}

template <typename T>
inline T slices_max(const Slice<T>& s) {
    if (s.len == 0) {
        panic(std::string("slices.Max: empty list"));
    }
    T best = s[0];
    std::size_t i = 1;
    while (i < s.len) {
        if (best < s[i]) {
            best = s[i];
        }
        i += 1;
    }
    return best;
}

template <typename T>
inline T slices_min(const Slice<T>& s) {
    if (s.len == 0) {
        panic(std::string("slices.Min: empty list"));
    }
    T best = s[0];
    std::size_t i = 1;
    while (i < s.len) {
        if (s[i] < best) {
            best = s[i];
        }
        i += 1;
    }
    return best;
}

template <typename T, typename F>
inline T slices_max_func(const Slice<T>& s, const F& cmp) {
    if (s.len == 0) {
        panic(std::string("slices.MaxFunc: empty list"));
    }
    T best = s[0];
    std::size_t i = 1;
    while (i < s.len) {
        if (cmp(best, s[i]) < 0) {
            best = s[i];
        }
        i += 1;
    }
    return best;
}

template <typename T, typename F>
inline T slices_min_func(const Slice<T>& s, const F& cmp) {
    if (s.len == 0) {
        panic(std::string("slices.MinFunc: empty list"));
    }
    T best = s[0];
    std::size_t i = 1;
    while (i < s.len) {
        if (cmp(s[i], best) < 0) {
            best = s[i];
        }
        i += 1;
    }
    return best;
}

template <typename T>
inline void slices_reverse(Slice<T> s) {
    std::size_t i = 0;
    std::size_t j = s.len;
    while (i < j) {
        j -= 1;
        if (i >= j) {
            break;
        }
        T tmp = s[i];
        s[i] = s[j];
        s[j] = tmp;
        i += 1;
    }
}

template <typename T>
inline Slice<T> slices_clone(const Slice<T>& s) {
    if (s.len == 0) {
        return Slice<T>();
    }
    auto out = std::make_shared<std::vector<T>>();
    out->reserve(s.len);
    std::size_t i = 0;
    while (i < s.len) {
        out->push_back(s[i]);
        i += 1;
    }
    return Slice<T>(out, 0, out->size(), out->size());
}

template <typename T>
inline Slice<T> slices_compact(Slice<T> s) {
    if (s.len < 2) {
        return s;
    }
    std::size_t i = 1;
    std::size_t k = 1;
    while (k < s.len) {
        if (!(s[k] == s[k - 1])) {
            if (i != k) {
                s[i] = s[k];
            }
            i += 1;
        }
        k += 1;
    }
    k = i;
    while (k < s.len) {
        s[k] = T{};
        k += 1;
    }
    return Slice<T>(s.buf, s.off, i, s.cap);
}

template <typename T, typename F>
inline Slice<T> slices_compact_func(Slice<T> s, const F& eq) {
    if (s.len < 2) {
        return s;
    }
    std::size_t i = 1;
    std::size_t k = 1;
    while (k < s.len) {
        if (!eq(s[k], s[k - 1])) {
            if (i != k) {
                s[i] = s[k];
            }
            i += 1;
        }
        k += 1;
    }
    k = i;
    while (k < s.len) {
        s[k] = T{};
        k += 1;
    }
    return Slice<T>(s.buf, s.off, i, s.cap);
}

template <typename T>
inline Slice<T> slices_delete(Slice<T> s, std::int64_t i, std::int64_t j) {
    if (i < 0 || j < i || j > static_cast<std::int64_t>(s.len)) {
        panic(std::string("slices.Delete: index out of range"));
    }
    if (i == j) {
        return s;
    }
    const std::size_t from = s.off + static_cast<std::size_t>(i);
    const std::size_t to = s.off + static_cast<std::size_t>(j);
    const std::size_t end = s.off + s.len;
    std::copy(s.buf->begin() + static_cast<std::ptrdiff_t>(to),
              s.buf->begin() + static_cast<std::ptrdiff_t>(end),
              s.buf->begin() + static_cast<std::ptrdiff_t>(from));
    const std::size_t newlen = s.len - static_cast<std::size_t>(j - i);
    std::size_t k = s.off + newlen;
    while (k < end) {
        (*s.buf)[k] = T{};
        k += 1;
    }
    return Slice<T>(s.buf, s.off, newlen, s.cap);
}

template <typename T, typename F>
inline Slice<T> slices_delete_func(Slice<T> s, const F& del) {
    std::size_t i = 0;
    std::size_t j = 0;
    while (j < s.len) {
        if (!del(s[j])) {
            if (i != j) {
                s[i] = s[j];
            }
            i += 1;
        }
        j += 1;
    }
    j = i;
    while (j < s.len) {
        s[j] = T{};
        j += 1;
    }
    return Slice<T>(s.buf, s.off, i, s.cap);
}

template <typename T>
inline Slice<T> slices_insert(Slice<T> s, std::int64_t i) {
    if (i < 0 || i > static_cast<std::int64_t>(s.len)) {
        panic(std::string("slices.Insert: index out of range"));
    }
    return s;
}

template <typename T, typename U>
inline Slice<T> slices_insert(Slice<T> s, std::int64_t i,
                              std::initializer_list<U> vs) {
    if (i < 0 || i > static_cast<std::int64_t>(s.len)) {
        panic(std::string("slices.Insert: index out of range"));
    }
    const std::size_t n = vs.size();
    if (n == 0) {
        return s;
    }
    const std::size_t m = s.len + n;
    if (m <= s.cap && s.buf != nullptr) {
        auto& buf = *s.buf;
        const std::size_t at = s.off + static_cast<std::size_t>(i);
        std::copy_backward(buf.begin() + static_cast<std::ptrdiff_t>(at),
                           buf.begin()
                               + static_cast<std::ptrdiff_t>(s.off + s.len),
                           buf.begin() + static_cast<std::ptrdiff_t>(s.off + m));
        std::size_t vi = 0;
        for (const U& v : vs) {
            (*s.buf)[at + vi] = static_cast<T>(v);
            vi += 1;
        }
        return Slice<T>(s.buf, s.off, m, s.cap);
    }
    std::size_t next = s.cap > 0 ? s.cap * 2 : m;
    if (next < m) {
        next = m;
    }
    auto out = std::make_shared<std::vector<T>>(next);
    std::size_t w = 0;
    std::size_t k = 0;
    while (k < static_cast<std::size_t>(i)) {
        (*out)[w] = s[k];
        w += 1;
        k += 1;
    }
    for (const U& v : vs) {
        (*out)[w] = static_cast<T>(v);
        w += 1;
    }
    while (k < s.len) {
        (*out)[w] = s[k];
        w += 1;
        k += 1;
    }
    return Slice<T>(out, 0, m, next);
}

template <typename T>
inline Slice<T> slices_replace(Slice<T> s, std::int64_t i, std::int64_t j) {
    if (i < 0 || j < i || j > static_cast<std::int64_t>(s.len)) {
        panic(std::string("slices.Replace: index out of range"));
    }
    return slices_delete(s, i, j);
}

template <typename T, typename U>
inline Slice<T> slices_replace(Slice<T> s, std::int64_t i, std::int64_t j,
                               std::initializer_list<U> vs) {
    if (i < 0 || j < i || j > static_cast<std::int64_t>(s.len)) {
        panic(std::string("slices.Replace: index out of range"));
    }
    if (i == j) {
        return slices_insert(s, i, vs);
    }
    const std::size_t n = vs.size();
    if (n == 0) {
        return slices_delete(s, i, j);
    }
    const std::size_t tot = s.len - static_cast<std::size_t>(j - i) + n;
    if (tot <= s.cap && s.buf != nullptr) {
        auto& buf = *s.buf;
        const std::size_t at = s.off + static_cast<std::size_t>(i);
        const std::size_t tail = s.off + static_cast<std::size_t>(j);
        const std::size_t end = s.off + s.len;
        if (n < static_cast<std::size_t>(j - i)) {
            std::copy(buf.begin() + static_cast<std::ptrdiff_t>(tail),
                      buf.begin() + static_cast<std::ptrdiff_t>(end),
                      buf.begin() + static_cast<std::ptrdiff_t>(at + n));
        } else if (n > static_cast<std::size_t>(j - i)) {
            std::copy_backward(
                buf.begin() + static_cast<std::ptrdiff_t>(tail),
                buf.begin() + static_cast<std::ptrdiff_t>(end),
                buf.begin() + static_cast<std::ptrdiff_t>(s.off + tot));
        }
        std::size_t vi = 0;
        for (const U& v : vs) {
            (*s.buf)[at + vi] = static_cast<T>(v);
            vi += 1;
        }
        if (tot < s.len) {
            std::size_t k = s.off + tot;
            while (k < end) {
                (*s.buf)[k] = T{};
                k += 1;
            }
        }
        return Slice<T>(s.buf, s.off, tot, s.cap);
    }
    std::size_t next = s.cap > 0 ? s.cap * 2 : tot;
    if (next < tot) {
        next = tot;
    }
    auto out = std::make_shared<std::vector<T>>(next);
    std::size_t w = 0;
    std::size_t k = 0;
    while (k < static_cast<std::size_t>(i)) {
        (*out)[w] = s[k];
        w += 1;
        k += 1;
    }
    for (const U& v : vs) {
        (*out)[w] = static_cast<T>(v);
        w += 1;
    }
    k = static_cast<std::size_t>(j);
    while (k < s.len) {
        (*out)[w] = s[k];
        w += 1;
        k += 1;
    }
    return Slice<T>(out, 0, tot, next);
}

template <typename T>
inline Slice<T> slices_grow(Slice<T> s, std::int64_t n) {
    if (n < 0) {
        panic(std::string("slices.Grow: negative count"));
    }
    if (s.cap - s.len >= static_cast<std::size_t>(n)) {
        return s;
    }
    const std::size_t need = s.len + static_cast<std::size_t>(n);
    std::size_t next = s.cap > 0 ? s.cap * 2 : need;
    if (next < need) {
        next = need;
    }
    auto out = std::make_shared<std::vector<T>>(next);
    std::size_t k = 0;
    while (k < s.len) {
        (*out)[k] = s[k];
        k += 1;
    }
    return Slice<T>(out, 0, s.len, next);
}

template <typename T>
inline Slice<T> slices_clip(const Slice<T>& s) {
    return Slice<T>(s.buf, s.off, s.len, s.len);
}

template <typename T>
inline Slice<T> slices_repeat(const Slice<T>& s, std::int64_t count) {
    if (count < 0) {
        panic(std::string("slices.Repeat: negative count"));
    }
    if (count == 0 || s.len == 0) {
        return Slice<T>();
    }
    const std::size_t n = static_cast<std::size_t>(count);
    if (s.len > std::numeric_limits<std::size_t>::max() / n) {
        panic(std::string("slices: Repeat count causes overflow"));
    }
    const std::size_t total = s.len * n;
    auto out = std::make_shared<std::vector<T>>();
    if (total > out->max_size()) {
        panic(std::string("slices: Repeat count causes overflow"));
    }
    out->reserve(total);
    std::int64_t c = 0;
    while (c < count) {
        std::size_t k = 0;
        while (k < s.len) {
            out->push_back(s[k]);
            k += 1;
        }
        c += 1;
    }
    return Slice<T>(out, 0, out->size(), out->size());
}

template <typename T>
inline Slice<T> slices_concat(std::initializer_list<Slice<T>> parts) {
    std::size_t total = 0;
    for (const Slice<T>& p : parts) {
        total += p.len;
    }
    if (total == 0) {
        return Slice<T>();
    }
    auto out = std::make_shared<std::vector<T>>();
    out->reserve(total);
    for (const Slice<T>& p : parts) {
        std::size_t k = 0;
        while (k < p.len) {
            out->push_back(p[k]);
            k += 1;
        }
    }
    return Slice<T>(out, 0, out->size(), out->size());
}

// cmp.Compare and cmp.Less for ordered values.
template <typename T>
inline std::int64_t cmp_compare(const T& a, const T& b) {
    if (a < b) {
        return -1;
    }
    if (b < a) {
        return 1;
    }
    return 0;
}

template <typename T>
inline bool cmp_less(const T& a, const T& b) {
    return a < b;
}

// cmp.Or returns the first non-zero argument.
template <typename T>
inline T cmp_or(T v) {
    return v;
}

template <typename T, typename... Rest>
inline T cmp_or(T v, Rest... rest) {
    if (!(v == T{})) {
        return v;
    }
    return cmp_or<T>(rest...);
}

} // namespace gocpp

#endif // GOCPP_SLICES_HPP
