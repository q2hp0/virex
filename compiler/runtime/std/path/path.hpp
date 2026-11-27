#ifndef GOCPP_STD_PATH_PATH_HPP
#define GOCPP_STD_PATH_PATH_HPP

namespace gocpp {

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

} // namespace gocpp

#endif // GOCPP_STD_PATH_PATH_HPP
