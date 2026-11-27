#ifndef GOCPP_STD_FMT_FMT_HPP
#define GOCPP_STD_FMT_FMT_HPP

// fmt package helpers for c++ emitted by the go to c++ compiler.

#include <cstdint>
#include <string>
#include <tuple>

namespace gocpp {

// fmt.Fprint and friends. the writer is resolved statically, so the formatted
// text is built first and then handed to the matching sink. the reported count
// is the byte count of the text, as in go.
template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprint(OsFile* f,
                                                  const Args&... args) {
    return os_file_write_string(f, sprint(args...));
}

template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprint(BufWriter* w,
                                                  const Args&... args) {
    return bufio_writer_write_string(w, sprint(args...));
}

template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprintln(OsFile* f,
                                                    const Args&... args) {
    return os_file_write_string(f, sprintln(args...));
}

template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprintln(BufWriter* w,
                                                    const Args&... args) {
    return bufio_writer_write_string(w, sprintln(args...));
}

template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprintf(OsFile* f,
                                                   const std::string& fmt,
                                                   const Args&... args) {
    return os_file_write_string(f, sprintf(fmt, args...));
}

template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprintf(BufWriter* w,
                                                   const std::string& fmt,
                                                   const Args&... args) {
    return bufio_writer_write_string(w, sprintf(fmt, args...));
}

template <typename... Args>
inline Slice<std::uint8_t> fmt_append(Slice<std::uint8_t> dst,
                                     const Args&... args) {
    const std::string s = sprint(args...);
    const std::size_t dlen = dst.len;
    auto buf = std::make_shared<std::vector<std::uint8_t>>(dlen + s.size(), 0);
    for (std::size_t i = 0; i < dlen; i++) {
        (*buf)[i] = dst[i];
    }
    for (std::size_t i = 0; i < s.size(); i++) {
        (*buf)[dlen + i] = static_cast<std::uint8_t>(s[i]);
    }
    return Slice<std::uint8_t>(buf, 0, dlen + s.size(), dlen + s.size());
}

template <typename... Args>
inline Slice<std::uint8_t> fmt_appendln(Slice<std::uint8_t> dst,
                                       const Args&... args) {
    const std::string s = sprintln(args...);
    const std::size_t dlen = dst.len;
    auto buf = std::make_shared<std::vector<std::uint8_t>>(dlen + s.size(), 0);
    for (std::size_t i = 0; i < dlen; i++) {
        (*buf)[i] = dst[i];
    }
    for (std::size_t i = 0; i < s.size(); i++) {
        (*buf)[dlen + i] = static_cast<std::uint8_t>(s[i]);
    }
    return Slice<std::uint8_t>(buf, 0, dlen + s.size(), dlen + s.size());
}

template <typename... Args>
inline Slice<std::uint8_t> fmt_appendf(Slice<std::uint8_t> dst,
                                      const std::string& fmt,
                                      const Args&... args) {
    const std::string s = sprintf(fmt, args...);
    const std::size_t dlen = dst.len;
    auto buf = std::make_shared<std::vector<std::uint8_t>>(dlen + s.size(), 0);
    for (std::size_t i = 0; i < dlen; i++) {
        (*buf)[i] = dst[i];
    }
    for (std::size_t i = 0; i < s.size(); i++) {
        (*buf)[dlen + i] = static_cast<std::uint8_t>(s[i]);
    }
    return Slice<std::uint8_t>(buf, 0, dlen + s.size(), dlen + s.size());
}

} // namespace gocpp

#endif // GOCPP_STD_FMT_FMT_HPP
