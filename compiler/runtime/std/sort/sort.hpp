// sort.Interface and container/heap support.
//
// go's sort and heap packages operate on values through an interface, so the
// runtime drives them the same way: every operation is a dynamic method call
// on a gocpp::Iface. the algorithms are ordinary c++ implementations; only the
// element access goes through the interface, which keeps the ordering
// semantics identical to go without special casing the concrete type.

#ifndef GOCPP_STD_GOCPP_SORT_HPP
#define GOCPP_STD_GOCPP_SORT_HPP

#include <string>

#include <cstdint>

#include <functional>

#include <algorithm>

namespace gocpp {

// a thin view over a sort.Interface value. every accessor boxes its integer
// arguments the same way the emitter boxes arguments at an interface call
// site, so a user method declared with int parameters unboxes cleanly.
struct SortView {
    Iface v;

    std::int64_t len() const {
        return iface_call1<std::int64_t>(v, "Len", std::vector<Any>{});
    }

    bool less(std::int64_t i, std::int64_t j) const {
        return iface_call1<bool>(v, "Less",
            std::vector<Any>{Any(i), Any(j)});
    }

    void swap(std::int64_t i, std::int64_t j) {
        iface_call_void(v, "Swap", std::vector<Any>{Any(i), Any(j)});
    }
};

// --- sort.Sort -------------------------------------------------------------
//
// an introsort: quicksort with a median of three pivot, insertion sort for
// short ranges, and a heapsort fallback once the recursion budget runs out.
// the ordering of equal elements is unspecified, exactly like sort.Sort.

inline void sort_insertion(SortView& d, std::int64_t a, std::int64_t b) {
    std::int64_t i = a + 1;
    while (i < b) {
        std::int64_t j = i;
        while (j > a && d.less(j, j - 1)) {
            d.swap(j, j - 1);
            j -= 1;
        }
        i += 1;
    }
}

inline void sort_sift_down(SortView& d, std::int64_t lo, std::int64_t hi,
                           std::int64_t first) {
    std::int64_t root = first;
    while (true) {
        std::int64_t child = 2 * root + 1;
        if (child >= hi - lo) {
            break;
        }
        if (child + 1 < hi - lo && d.less(lo + child, lo + child + 1)) {
            child += 1;
        }
        if (!d.less(lo + root, lo + child)) {
            break;
        }
        d.swap(lo + root, lo + child);
        root = child;
    }
}

inline void sort_heap_range(SortView& d, std::int64_t a, std::int64_t b) {
    const std::int64_t n = b - a;
    std::int64_t i = n / 2 - 1;
    while (i >= 0) {
        sort_sift_down(d, a, b, i);
        i -= 1;
    }
    i = n - 1;
    while (i > 0) {
        d.swap(a, a + i);
        sort_sift_down(d, a, a + i, 0);
        i -= 1;
    }
}

inline void sort_quick(SortView& d, std::int64_t a, std::int64_t b,
                       int depth) {
    while (b - a > 12) {
        if (depth == 0) {
            sort_heap_range(d, a, b);
            return;
        }
        depth -= 1;
        const std::int64_t m = a + (b - a) / 2;
        if (d.less(m, a)) {
            d.swap(m, a);
        }
        if (d.less(b - 1, m)) {
            d.swap(b - 1, m);
        }
        if (d.less(m, a)) {
            d.swap(m, a);
        }
        d.swap(m, b - 1);
        std::int64_t store = a;
        std::int64_t j = a;
        while (j < b - 1) {
            if (d.less(j, b - 1)) {
                d.swap(store, j);
                store += 1;
            }
            j += 1;
        }
        d.swap(store, b - 1);
        if (store - a < b - (store + 1)) {
            sort_quick(d, a, store, depth);
            a = store + 1;
        } else {
            sort_quick(d, store + 1, b, depth);
            b = store;
        }
    }
    sort_insertion(d, a, b);
}

inline void sort_sort(const Iface& data) {
    SortView d{data};
    const std::int64_t n = d.len();
    if (n < 2) {
        return;
    }
    int depth = 0;
    std::int64_t span = n;
    while (span > 1) {
        span >>= 1;
        depth += 1;
    }
    sort_quick(d, 0, n, 2 * depth);
}

// --- sort.Stable -----------------------------------------------------------
//
// a bottom up merge sort over an index array, followed by an in-place
// permutation of the data. ties always take the left run, so the result is
// stable in the same sense as sort.Stable.

inline void sort_stable(const Iface& data) {
    SortView d{data};
    const std::int64_t n = d.len();
    if (n < 2) {
        return;
    }
    std::vector<std::int64_t> idx(static_cast<std::size_t>(n));
    std::vector<std::int64_t> tmp(static_cast<std::size_t>(n));
    std::int64_t k = 0;
    while (k < n) {
        idx[static_cast<std::size_t>(k)] = k;
        k += 1;
    }
    std::int64_t width = 1;
    while (width < n) {
        std::int64_t lo = 0;
        while (lo < n) {
            const std::int64_t mid = std::min(lo + width, n);
            const std::int64_t hi = std::min(lo + 2 * width, n);
            std::int64_t i = lo;
            std::int64_t j = mid;
            std::int64_t out = lo;
            while (i < mid && j < hi) {
                if (d.less(idx[static_cast<std::size_t>(j)],
                           idx[static_cast<std::size_t>(i)])) {
                    tmp[static_cast<std::size_t>(out)] =
                        idx[static_cast<std::size_t>(j)];
                    j += 1;
                } else {
                    tmp[static_cast<std::size_t>(out)] =
                        idx[static_cast<std::size_t>(i)];
                    i += 1;
                }
                out += 1;
            }
            while (i < mid) {
                tmp[static_cast<std::size_t>(out)] =
                    idx[static_cast<std::size_t>(i)];
                i += 1;
                out += 1;
            }
            while (j < hi) {
                tmp[static_cast<std::size_t>(out)] =
                    idx[static_cast<std::size_t>(j)];
                j += 1;
                out += 1;
            }
            lo += 2 * width;
        }
        idx.swap(tmp);
        width *= 2;
    }
    // idx[k] is the original position of the element that belongs at k. turn
    // that into the destination of each current position and walk the cycles.
    std::vector<std::int64_t> dest(static_cast<std::size_t>(n));
    k = 0;
    while (k < n) {
        dest[static_cast<std::size_t>(idx[static_cast<std::size_t>(k)])] = k;
        k += 1;
    }
    k = 0;
    while (k < n) {
        while (dest[static_cast<std::size_t>(k)] != k) {
            const std::int64_t j = dest[static_cast<std::size_t>(k)];
            d.swap(k, j);
            std::swap(dest[static_cast<std::size_t>(k)],
                      dest[static_cast<std::size_t>(j)]);
        }
        k += 1;
    }
}

inline bool sort_is_sorted(const Iface& data) {
    SortView d{data};
    const std::int64_t n = d.len();
    std::int64_t i = 1;
    while (i < n) {
        if (d.less(i, i - 1)) {
            return false;
        }
        i += 1;
    }
    return true;
}

// --- sort.Reverse ----------------------------------------------------------
//
// the reverse adapter is a runtime type, so its dispatch table is built here
// rather than by the emitter.

struct ReverseSorter {
    Iface inner;
};

// printing a reverse adapter shows the wrapped value, matching go where the
// adapter has no String method of its own.
inline std::string format_value(const format_spec& spec,
                                const ReverseSorter& v) {
    return format_value(spec, v.inner);
}

inline void write_value(std::ostream& out, const ReverseSorter& v) {
    write_value(out, v.inner);
}

inline std::vector<Any> sort_reverse_invoke(const void* self,
                                            const char* method,
                                            const std::vector<Any>& args) {
    const ReverseSorter& r = *static_cast<const ReverseSorter*>(self);
    if (std::strcmp(method, "Len") == 0) {
        return std::vector<Any>{Any(iface_call1<std::int64_t>(
            r.inner, "Len", std::vector<Any>{}))};
    }
    if (std::strcmp(method, "Less") == 0) {
        const std::int64_t i = any_assert<std::int64_t>(args[0]);
        const std::int64_t j = any_assert<std::int64_t>(args[1]);
        return std::vector<Any>{Any(iface_call1<bool>(
            r.inner, "Less", std::vector<Any>{Any(j), Any(i)}))};
    }
    if (std::strcmp(method, "Swap") == 0) {
        const std::int64_t i = any_assert<std::int64_t>(args[0]);
        const std::int64_t j = any_assert<std::int64_t>(args[1]);
        iface_call_void(r.inner, "Swap", std::vector<Any>{Any(i), Any(j)});
        return std::vector<Any>{};
    }
    panic(std::string("interface method ") + method + " not found");
}

inline Iface sort_reverse(const Iface& inner) {
    static const char* const names[] = {"Len", "Less", "Swap"};
    static const IfaceTable table = {names, 3, &sort_reverse_invoke};
    // dispatch looks the table up by the dynamic tag, so register it too.
    static const bool registered =
        register_iface_table(any_tag<ReverseSorter>(), &table);
    (void)registered;
    ReverseSorter sorter{inner};
    Iface f;
    static_cast<Any&>(f) = Any(sorter);
    f.vt = &table;
    return f;
}

// --- container/heap --------------------------------------------------------

inline void heap_up(SortView& h, std::int64_t j) {
    while (true) {
        const std::int64_t i = (j - 1) / 2;
        if (i == j || !h.less(j, i)) {
            break;
        }
        h.swap(i, j);
        j = i;
    }
}

inline bool heap_down(SortView& h, std::int64_t i0, std::int64_t n) {
    std::int64_t i = i0;
    while (true) {
        const std::int64_t j1 = 2 * i + 1;
        if (j1 >= n) {
            break;
        }
        std::int64_t j = j1;
        const std::int64_t j2 = j1 + 1;
        if (j2 < n && h.less(j2, j1)) {
            j = j2;
        }
        if (!h.less(j, i)) {
            break;
        }
        h.swap(i, j);
        i = j;
    }
    return i > i0;
}

inline void heap_init(const Iface& h) {
    SortView view{h};
    const std::int64_t n = view.len();
    std::int64_t i = n / 2 - 1;
    while (i >= 0) {
        heap_down(view, i, n);
        i -= 1;
    }
}

inline void heap_push(const Iface& h, const Any& x) {
    iface_call_void(h, "Push", std::vector<Any>{x});
    SortView view{h};
    heap_up(view, view.len() - 1);
}

inline Any heap_pop(const Iface& h) {
    SortView view{h};
    const std::int64_t n = view.len() - 1;
    view.swap(0, n);
    heap_down(view, 0, n);
    return iface_call1<Any>(h, "Pop", std::vector<Any>{});
}

inline void heap_fix(const Iface& h, std::int64_t i) {
    SortView view{h};
    const std::int64_t n = view.len();
    if (!heap_down(view, i, n)) {
        heap_up(view, i);
    }
}

inline Any heap_remove(const Iface& h, std::int64_t i) {
    SortView view{h};
    const std::int64_t n = view.len() - 1;
    if (n != i) {
        view.swap(i, n);
        if (!heap_down(view, i, n)) {
            heap_up(view, i);
        }
    }
    return iface_call1<Any>(h, "Pop", std::vector<Any>{});
}

// ---- slice/slice-stable/search helpers (extracted from gocpp_std.hpp) ----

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

} // namespace gocpp

#endif // GOCPP_STD_GOCPP_SORT_HPP
