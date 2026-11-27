#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace gocpp {

struct GoSuffixArray {
    std::vector<unsigned char> data;
    std::vector<std::int64_t> sa;
};

inline GoSuffixArray* suffixarray_new(const Slice<std::uint8_t>& data) {
    auto* idx = new GoSuffixArray();
    idx->data.resize(data.size());
    for (std::size_t i = 0; i < data.size(); i++) {
        idx->data[i] = static_cast<unsigned char>(data[static_cast<std::int64_t>(i)]);
    }
    std::int64_t n = static_cast<std::int64_t>(idx->data.size());
    idx->sa.resize(static_cast<std::size_t>(n));
    for (std::int64_t i = 0; i < n; i++) {
        idx->sa[static_cast<std::size_t>(i)] = i;
    }
    const auto& d = idx->data;
    std::sort(idx->sa.begin(), idx->sa.end(),
              [&d, n](std::int64_t a, std::int64_t b) {
                  std::int64_t la = n - a;
                  std::int64_t lb = n - b;
                  int cmp = std::memcmp(d.data() + a, d.data() + b,
                                        static_cast<std::size_t>(la < lb ? la : lb));
                  if (cmp != 0) return cmp < 0;
                  return la < lb;
              });
    return idx;
}

inline Slice<std::uint8_t> suffixarray_bytes(GoSuffixArray* idx) {
    if (idx == nullptr) {
        return make_slice<std::uint8_t>(0);
    }
    auto out = make_slice<std::uint8_t>(static_cast<std::int64_t>(idx->data.size()));
    for (std::size_t i = 0; i < idx->data.size(); i++) {
        out[static_cast<std::int64_t>(i)] = static_cast<std::uint8_t>(idx->data[i]);
    }
    return out;
}

inline Slice<std::int64_t> suffixarray_lookup(GoSuffixArray* idx,
                                              const Slice<std::uint8_t>& s,
                                              std::int64_t n) {
    if (idx == nullptr) {
        return Slice<std::int64_t>(nullptr);
    }
    if (s.size() == 0 || n == 0) {
        return Slice<std::int64_t>(nullptr);
    }
    std::vector<unsigned char> pat;
    pat.resize(s.size());
    for (std::size_t i = 0; i < s.size(); i++) {
        pat[i] = static_cast<unsigned char>(s[static_cast<std::int64_t>(i)]);
    }
    const auto& d = idx->data;
    std::int64_t dlen = static_cast<std::int64_t>(d.size());
    std::int64_t plen = static_cast<std::int64_t>(pat.size());

    auto cmp_prefix = [&](std::int64_t offset) -> int {
        std::int64_t maxc = dlen - offset;
        std::int64_t lim = plen < maxc ? plen : maxc;
        if (lim > 0) {
            int c = std::memcmp(d.data() + offset, pat.data(),
                                static_cast<std::size_t>(lim));
            if (c < 0) return -1;
            if (c > 0) return 1;
        }
        if (maxc < plen) return -1;
        return 0;
    };

    auto it_lo = std::lower_bound(idx->sa.begin(), idx->sa.end(), 0,
                                  [&](std::int64_t off, int) {
                                      return cmp_prefix(off) < 0;
                                  });
    auto it_hi = std::lower_bound(idx->sa.begin(), idx->sa.end(), 0,
                                  [&](std::int64_t off, int) {
                                      return cmp_prefix(off) <= 0;
                                  });

    std::int64_t count = static_cast<std::int64_t>(it_hi - it_lo);
    if (count <= 0) {
        return Slice<std::int64_t>(nullptr);
    }
    if (n >= 0 && n < count) count = n;
    auto out = make_slice<std::int64_t>(count);
    for (std::int64_t i = 0; i < count; i++) {
        out[i] = *(it_lo + static_cast<std::ptrdiff_t>(i));
    }
    return out;
}

} // namespace gocpp
