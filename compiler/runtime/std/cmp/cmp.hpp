#ifndef GOCPP_STD_CMP_CMP_HPP
#define GOCPP_STD_CMP_CMP_HPP

namespace gocpp {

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

#endif // GOCPP_STD_CMP_CMP_HPP
