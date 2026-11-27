// maps: the go 1.21 generic map helpers, written as c++ templates.
//
// every helper takes a gocpp::Map<K, V>, the same shared-storage map the rest
// of the runtime uses. Keys are walked in sorted order so generated programs
// stay deterministic even though go leaves map order unspecified.

#ifndef GOCPP_STD_GOCPP_MAPS_HPP
#define GOCPP_STD_GOCPP_MAPS_HPP

namespace gocpp {

// Clone returns a copy of m. A nil map clones to a nil map, matching go.
template <typename K, typename V>
inline Map<K, V> maps_clone(const Map<K, V>& m) {
    if (!m.data) {
        return Map<K, V>();
    }
    Map<K, V> out = make_map<K, V>();
    for (const auto& item : *m.data) {
        (*out.data)[item.first] = item.second;
    }
    return out;
}

// Copy writes every entry of src into dst. Writing through a nil map panics.
template <typename K, typename V>
inline void maps_copy(Map<K, V>& dst, const Map<K, V>& src) {
    if (!src.data) {
        return;
    }
    for (const auto& item : *src.data) {
        map_set(dst, item.first, item.second);
    }
}

// Equal reports whether both maps hold the same keys with equal values. A nil
// map and an empty map are equal, as in go.
template <typename K, typename V>
inline bool maps_equal(const Map<K, V>& a, const Map<K, V>& b) {
    if (a.size() != b.size()) {
        return false;
    }
    if (!a.data) {
        return true;
    }
    for (const auto& item : *a.data) {
        if (!b.data) {
            return false;
        }
        const auto it = b.data->find(item.first);
        if (it == b.data->end() || !(it->second == item.second)) {
            return false;
        }
    }
    return true;
}

template <typename K, typename V, typename F>
inline bool maps_equal_func(const Map<K, V>& a, const Map<K, V>& b,
                            const F& eq) {
    if (a.size() != b.size()) {
        return false;
    }
    if (!a.data) {
        return true;
    }
    for (const auto& item : *a.data) {
        if (!b.data) {
            return false;
        }
        const auto it = b.data->find(item.first);
        if (it == b.data->end() || !eq(item.second, it->second)) {
            return false;
        }
    }
    return true;
}

template <typename K, typename V>
inline Slice<K> maps_keys(const Map<K, V>& m) {
    std::vector<K> keys = map_sorted_keys(m);
    auto out = std::make_shared<std::vector<K>>(std::move(keys));
    return Slice<K>(out, 0, out->size(), out->size());
}

template <typename K, typename V>
inline Slice<V> maps_values(const Map<K, V>& m) {
    std::vector<K> keys = map_sorted_keys(m);
    auto out = std::make_shared<std::vector<V>>();
    out->reserve(keys.size());
    for (const K& key : keys) {
        out->push_back(map_get(m, key));
    }
    return Slice<V>(out, 0, out->size(), out->size());
}

// DeleteFunc removes every entry for which f(key, value) is true.
template <typename K, typename V, typename F>
inline void maps_delete_func(Map<K, V>& m, const F& f) {
    if (!m.data) {
        return;
    }
    std::vector<K> doomed;
    for (const K& key : map_sorted_keys(m)) {
        if (f(key, map_get(m, key))) {
            doomed.push_back(key);
        }
    }
    for (const K& key : doomed) {
        m.data->erase(key);
    }
}

} // namespace gocpp

#endif // GOCPP_STD_GOCPP_MAPS_HPP
