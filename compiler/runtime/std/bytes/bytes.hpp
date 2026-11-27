#ifndef GOCPP_STD_BYTES_BYTES_HPP
#define GOCPP_STD_BYTES_BYTES_HPP

namespace gocpp {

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

} // namespace gocpp

#endif // GOCPP_STD_BYTES_BYTES_HPP
