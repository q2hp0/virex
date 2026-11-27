#ifndef GOCPP_STD_STRINGS_STRINGS_HPP
#define GOCPP_STD_STRINGS_STRINGS_HPP

namespace gocpp {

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

inline bool strings_contains_func(
    const std::string& s, const std::function<bool(std::int32_t)>& f) {
    return strings_index_func(s, f) >= 0;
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

} // namespace gocpp

#endif // GOCPP_STD_STRINGS_STRINGS_HPP
