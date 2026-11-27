#ifndef GOCPP_STD_PATH_FILEPATH_FILEPATH_HPP
#define GOCPP_STD_PATH_FILEPATH_FILEPATH_HPP

// path/filepath support for c++ emitted by the go to c++ compiler.

#include <algorithm>
#include <cerrno>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <limits.h>
#include <string>
#include <sys/stat.h>
#include <tuple>
#include <unistd.h>
#include <utility>
#include <vector>

namespace gocpp {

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

inline bool filepath_is_local(const std::string& path) {
    // lexical, unix semantics: not empty, not absolute, does not escape root.
    if (path.empty()) return false;
    if (path[0] == '/') return false;
    std::size_t depth = 0;
    std::size_t start = 0;
    while (start <= path.size()) {
        const std::size_t pos = path.find('/', start);
        const std::size_t width = pos == std::string::npos ? std::string::npos : pos - start;
        const std::string part = path.substr(start, width);
        if (part.empty() || part == ".") {
            // empty (double/trailing slash) and dot elements do not affect locality.
        } else if (part == "..") {
            if (depth == 0) return false;
            depth -= 1;
        } else {
            depth += 1;
        }
        if (pos == std::string::npos) break;
        start = pos + 1;
    }
    (void)depth;
    return true;
}

inline std::tuple<std::string, Error> filepath_localize(const std::string& path) {
    // unix: must be local and lexical. lexical here means no '.' or '..'
    // elements and no empty path elements; must not be absolute.
    // "." is the only accepted form containing a dot element.
    if (path.empty()) return std::make_tuple(std::string(), new_error("path is not local"));
    if (path[0] == '/') return std::make_tuple(std::string(), new_error("path is not local"));
    if (path == ".") return std::make_tuple(std::string("."), Error{});
    std::size_t start = 0;
    while (start <= path.size()) {
        const std::size_t pos = path.find('/', start);
        const std::size_t width = pos == std::string::npos ? std::string::npos : pos - start;
        const std::string part = path.substr(start, width);
        if (part.empty() || part == "." || part == "..") {
            return std::make_tuple(std::string(), new_error("path is not lexical"));
        }
        if (pos == std::string::npos) break;
        start = pos + 1;
    }
    if (!filepath_is_local(path)) return std::make_tuple(std::string(), new_error("path is not local"));
    return std::make_tuple(path, Error{});
}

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

} // namespace gocpp

#endif // GOCPP_STD_PATH_FILEPATH_FILEPATH_HPP
