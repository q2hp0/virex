#ifndef GOCPP_STD_IO_IO_HPP
#define GOCPP_STD_IO_IO_HPP

// io package helpers for c++ emitted by the go to c++ compiler.

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "sentinels.hpp"

namespace gocpp {

// io.Discard is a writer that accepts and drops every byte. it is modelled as
// the /dev/null file handle so every existing writer overload accepts it. the
// descriptor is opened once and never closed, matching the package value.
inline OsFile* io_discard() {
    static OsFile* discard = [] {
        const int fd = ::open("/dev/null", O_WRONLY | O_CLOEXEC);
        return os_file_new(fd, "/dev/null", false);
    }();
    return discard;
}

// io helpers over the concrete sources and sinks the subset understands.
inline std::tuple<Slice<std::uint8_t>, Error> io_read_all(OsFile* f) {
    constexpr std::size_t max_read_all = 256u * 1024u * 1024u;
    std::vector<std::uint8_t> data;
    std::uint8_t chunk[65536];
    while (true) {
        auto [n, err] = os_file_read_raw(f, chunk, sizeof(chunk));
        if (n > 0) {
            const std::size_t nn = static_cast<std::size_t>(n);
            if (data.size() > max_read_all - nn) {
                return std::make_tuple(bytes_from_vector(std::move(data)),
                                       new_error("io.ReadAll: output too large"));
            }
            data.insert(data.end(), chunk, chunk + nn);
        }
        if (!err.nil) {
            if (err.ident == -1) {
                break;
            }
            return std::make_tuple(Slice<std::uint8_t>(), err);
        }
    }
    return std::make_tuple(bytes_from_vector(std::move(data)), Error{});
}

inline std::tuple<Slice<std::uint8_t>, Error> io_read_all(BufReader* r) {
    constexpr std::size_t max_read_all = 256u * 1024u * 1024u;
    bufio_reader_check(r);
    if (!r->err.nil) {
        return std::make_tuple(Slice<std::uint8_t>(), r->err);
    }
    std::vector<std::uint8_t> data(r->buf.begin()
                                       + static_cast<std::ptrdiff_t>(r->pos),
                                   r->buf.end());
    r->buf.clear();
    r->pos = 0;
    if (data.size() > max_read_all) {
        return std::make_tuple(bytes_from_vector(std::move(data)),
                               new_error("io.ReadAll: output too large"));
    }
    if (!r->eof) {
        std::uint8_t chunk[65536];
        while (true) {
            auto [n, err] = r->read(chunk, sizeof(chunk));
            if (n > 0) {
                const std::size_t nn = static_cast<std::size_t>(n);
                if (data.size() > max_read_all - nn) {
                    return std::make_tuple(bytes_from_vector(std::move(data)),
                                           new_error("io.ReadAll: output too large"));
                }
                data.insert(data.end(), chunk, chunk + nn);
            }
            if (!err.nil) {
                if (err.ident == -1) {
                    break;
                }
                return std::make_tuple(Slice<std::uint8_t>(), err);
            }
        }
        r->eof = true;
    }
    return std::make_tuple(bytes_from_vector(std::move(data)), Error{});
}

template <typename ReadFn, typename WriteFn>
inline std::tuple<std::int64_t, Error> io_copy_loop(ReadFn read, WriteFn write) {
    std::int64_t total = 0;
    std::uint8_t chunk[65536];
    while (true) {
        auto [n, err] = read(chunk, sizeof(chunk));
        if (n > 0) {
            auto [w, werr] = write(chunk, static_cast<std::size_t>(n));
            total += w;
            if (!werr.nil) {
                return std::make_tuple(total, werr);
            }
            if (w != n) {
                return std::make_tuple(total, new_error("io: short write"));
            }
        }
        if (!err.nil) {
            if (err.ident == -1) {
                return std::make_tuple(total, Error{});
            }
            return std::make_tuple(total, err);
        }
    }
}

inline std::tuple<std::int64_t, Error> io_copy(OsFile* dst, OsFile* src) {
    return io_copy_loop(
        [src](void* data, std::size_t len) {
            return os_file_read_raw(src, data, len);
        },
        [dst](const void* data, std::size_t len) {
            return os_file_write_raw(dst, data, len);
        });
}

inline std::tuple<std::int64_t, Error> io_copy(OsFile* dst, BufReader* src) {
    return io_copy_loop(
        [src](void* data, std::size_t len) {
            return bufio_reader_read_raw(src, data, len);
        },
        [dst](const void* data, std::size_t len) {
            return os_file_write_raw(dst, data, len);
        });
}

inline std::tuple<std::int64_t, Error> io_copy(BufWriter* dst, OsFile* src) {
    return io_copy_loop(
        [src](void* data, std::size_t len) {
            return os_file_read_raw(src, data, len);
        },
        [dst](const void* data, std::size_t len) {
            return bufio_writer_write_raw(dst, data, len);
        });
}

inline std::tuple<std::int64_t, Error> io_copy(BufWriter* dst,
                                               BufReader* src) {
    return io_copy_loop(
        [src](void* data, std::size_t len) {
            return bufio_reader_read_raw(src, data, len);
        },
        [dst](const void* data, std::size_t len) {
            return bufio_writer_write_raw(dst, data, len);
        });
}

inline std::tuple<std::int64_t, Error> io_write_string(OsFile* f,
                                                       const std::string& s) {
    return os_file_write_string(f, s);
}

inline std::tuple<std::int64_t, Error> io_write_string(BufWriter* w,
                                                       const std::string& s) {
    return bufio_writer_write_string(w, s);
}


} // namespace gocpp

#endif // GOCPP_STD_IO_IO_HPP
