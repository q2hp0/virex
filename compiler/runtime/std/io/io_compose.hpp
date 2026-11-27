#ifndef GOCPP_STD_IO_IO_COMPOSE_HPP
#define GOCPP_STD_IO_IO_COMPOSE_HPP

// io composition wrappers for c++ emitted by the go to c++ compiler.
//
// go's io package exposes reader and writer adapters that wrap other streams:
// MultiWriter fans one write out to several sinks, TeeReader copies what it
// reads into a sink, LimitReader stops after n bytes, MultiReader concatenates
// sources, and NopCloser adds a no-op Close. the subset models io.Reader and
// io.Writer as concrete handles, so each wrapper stores the underlying stream
// as a std::function built by io_reader_fn / io_writer_fn. the raw helpers are
// overloaded for every concrete stream the runtime already supports, which
// lets io.ReadAll, io.Copy, io.CopyN, io.WriteString, io.ReadFull, and
// io.ReadAtLeast treat the wrappers like any other stream.


#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace gocpp {

// one raw read or write as a callable, so a wrapper can hold any concrete
// stream without knowing its static type.
using IoReadFn =
    std::function<std::tuple<std::int64_t, Error>(void*, std::size_t)>;
using IoWriteFn =
    std::function<std::tuple<std::int64_t, Error>(const void*, std::size_t)>;

template <typename T>
inline IoReadFn io_reader_fn(T* r) {
    return [r](void* data, std::size_t len) {
        return io_read_raw(r, data, len);
    };
}

template <typename T>
inline IoWriteFn io_writer_fn(T* w) {
    return [w](const void* data, std::size_t len) {
        return io_write_raw(w, data, len);
    };
}

// MultiWriter writes the same bytes to every sink in order. a sink that
// reports an error stops the chain; a short write without an error is turned
// into io.ErrShortWrite, matching the reference implementation.
struct IoMultiWriter {
    std::vector<IoWriteFn> writers;

    std::tuple<std::int64_t, Error> write_raw(const void* data,
                                              std::size_t len) const {
        std::size_t i = 0;
        while (i < writers.size()) {
            auto [n, err] = writers[i](data, len);
            if (!err.nil) {
                return std::make_tuple(n, err);
            }
            if (static_cast<std::size_t>(n) != len) {
                return std::make_tuple(n, new_error("io: short write"));
            }
            i += 1;
        }
        return std::make_tuple(static_cast<std::int64_t>(len), Error{});
    }
};

// TeeReader copies each successful read into a writer before returning it.
struct IoTeeReader {
    IoReadFn reader;
    IoWriteFn writer;

    std::tuple<std::int64_t, Error> read_raw(void* data, std::size_t len) {
        auto [n, err] = reader(data, len);
        if (n < 0 || static_cast<std::uint64_t>(n) > len) {
            if (err.nil) {
                err = new_error("invalid read result");
            }
            return std::make_tuple(std::int64_t(0), err);
        }
        if (n > 0) {
            auto [wn, werr] = writer(data, static_cast<std::size_t>(n));
            if (wn < 0 || static_cast<std::uint64_t>(wn)
                               > static_cast<std::uint64_t>(n)) {
                if (werr.nil) {
                    werr = new_error("io: short write");
                }
                return std::make_tuple(n, werr);
            }
            if (!werr.nil) {
                return std::make_tuple(n, werr);
            }
            if (static_cast<std::size_t>(wn) != static_cast<std::size_t>(n)) {
                return std::make_tuple(n, new_error("io: short write"));
            }
        }
        return std::make_tuple(n, err);
    }
};

// LimitReader reads at most remaining bytes and then reports io.EOF.
struct IoLimitReader {
    IoReadFn reader;
    std::int64_t remaining = 0;

    std::tuple<std::int64_t, Error> read_raw(void* data, std::size_t len) {
        if (remaining <= 0) {
            return std::make_tuple(std::int64_t(0), io_eof());
        }
        std::size_t want = len;
        if (static_cast<std::int64_t>(want) > remaining) {
            want = static_cast<std::size_t>(remaining);
        }
        auto [n, err] = reader(data, want);
        if (n < 0 || static_cast<std::uint64_t>(n) > want) {
            if (err.nil) {
                err = new_error("invalid read result");
            }
            return std::make_tuple(std::int64_t(0), err);
        }
        remaining -= n;
        return std::make_tuple(n, err);
    }
};

// MultiReader concatenates sources, dropping each one once it reports io.EOF.
struct IoMultiReader {
    std::vector<IoReadFn> readers;
    std::size_t index = 0;

    std::tuple<std::int64_t, Error> read_raw(void* data, std::size_t len) {
        while (index < readers.size()) {
            auto [n, err] = readers[index](data, len);
            if (n < 0 || static_cast<std::uint64_t>(n) > len) {
                if (err.nil) {
                    err = new_error("invalid read result");
                }
                return std::make_tuple(std::int64_t(0), err);
            }
            if (n > 0 || err.ident != -1) {
                if (err.ident == -1) {
                    index += 1;
                }
                return std::make_tuple(n, err);
            }
            index += 1;
        }
        return std::make_tuple(std::int64_t(0), io_eof());
    }
};

// NopCloser adds a Close that does nothing.
struct IoNopCloser {
    IoReadFn reader;

    std::tuple<std::int64_t, Error> read_raw(void* data, std::size_t len) {
        return reader(data, len);
    }
};

inline std::tuple<std::int64_t, Error> io_read_raw(IoMultiReader* r,
                                                   void* data,
                                                   std::size_t len) {
    return r->read_raw(data, len);
}

inline std::tuple<std::int64_t, Error> io_read_raw(IoTeeReader* r, void* data,
                                                   std::size_t len) {
    return r->read_raw(data, len);
}

inline std::tuple<std::int64_t, Error> io_read_raw(IoLimitReader* r, void* data,
                                                   std::size_t len) {
    return r->read_raw(data, len);
}

inline std::tuple<std::int64_t, Error> io_read_raw(IoNopCloser* r, void* data,
                                                   std::size_t len) {
    return r->read_raw(data, len);
}

inline std::tuple<std::int64_t, Error> io_write_raw(IoMultiWriter* w,
                                                    const void* data,
                                                    std::size_t len) {
    return w->write_raw(data, len);
}

inline IoMultiWriter* io_multi_writer(std::vector<IoWriteFn> writers) {
    IoMultiWriter* w = new IoMultiWriter();
    w->writers = std::move(writers);
    return w;
}

inline IoMultiReader* io_multi_reader(std::vector<IoReadFn> readers) {
    IoMultiReader* r = new IoMultiReader();
    r->readers = std::move(readers);
    return r;
}

template <typename R, typename W>
inline IoTeeReader* io_tee_reader(R* r, W* w) {
    IoTeeReader* t = new IoTeeReader();
    t->reader = io_reader_fn(r);
    t->writer = io_writer_fn(w);
    return t;
}

template <typename R>
inline IoLimitReader* io_limit_reader(R* r, std::int64_t n) {
    IoLimitReader* l = new IoLimitReader();
    l->reader = io_reader_fn(r);
    l->remaining = n;
    return l;
}

template <typename R>
inline IoNopCloser* io_nop_closer(R* r) {
    IoNopCloser* n = new IoNopCloser();
    n->reader = io_reader_fn(r);
    return n;
}

// the wrapper methods. the checker maps Write, WriteString, Read, and Close to
// these free helpers, which keep the go spelling out of the runtime structs.
inline std::tuple<std::int64_t, Error> io_multi_writer_write(
    IoMultiWriter* w, Slice<std::uint8_t> p) {
    if (p.buf == nullptr) {
        return std::make_tuple(std::int64_t(0), Error{});
    }
    return w->write_raw(p.buf->data() + p.off, p.len);
}

inline std::tuple<std::int64_t, Error> io_multi_writer_write_string(
    IoMultiWriter* w, const std::string& s) {
    return w->write_raw(s.data(), s.size());
}

inline std::tuple<std::int64_t, Error> io_tee_reader_read(IoTeeReader* r,
                                                          Slice<std::uint8_t> p) {
    if (p.buf == nullptr) {
        return std::make_tuple(std::int64_t(0), Error{});
    }
    return r->read_raw(p.buf->data() + p.off, p.len);
}

inline std::tuple<std::int64_t, Error> io_limit_reader_read(
    IoLimitReader* r, Slice<std::uint8_t> p) {
    if (p.buf == nullptr) {
        return std::make_tuple(std::int64_t(0), Error{});
    }
    return r->read_raw(p.buf->data() + p.off, p.len);
}

inline std::tuple<std::int64_t, Error> io_multi_reader_read(
    IoMultiReader* r, Slice<std::uint8_t> p) {
    if (p.buf == nullptr) {
        return std::make_tuple(std::int64_t(0), Error{});
    }
    return r->read_raw(p.buf->data() + p.off, p.len);
}

inline std::tuple<std::int64_t, Error> io_nop_closer_read(
    IoNopCloser* r, Slice<std::uint8_t> p) {
    if (p.buf == nullptr) {
        return std::make_tuple(std::int64_t(0), Error{});
    }
    return r->read_raw(p.buf->data() + p.off, p.len);
}

inline Error io_nop_closer_close(IoNopCloser* r) {
    (void)r;
    return Error{};
}

// io.ReadAll over any remaining stream. the concrete overloads for the core
// streams stay the preferred candidates.
template <typename Src>
inline std::tuple<Slice<std::uint8_t>, Error> io_read_all(Src* r) {
    constexpr std::size_t max_read_all = 256u * 1024u * 1024u;
    std::vector<std::uint8_t> out;
    std::uint8_t chunk[65536];
    for (;;) {
        auto [n, err] = io_read_raw(r, chunk, sizeof(chunk));
        if (n < 0 || static_cast<std::uint64_t>(n) > sizeof(chunk)) {
            if (err.nil) {
                err = new_error("invalid read result");
            }
            auto part = std::make_shared<std::vector<std::uint8_t>>(
                std::move(out));
            const std::size_t pn = part->size();
            return std::make_tuple(
                Slice<std::uint8_t>(part, 0, pn, pn), err);
        }
        if (n > 0) {
            const std::size_t nn = static_cast<std::size_t>(n);
            if (out.size() > max_read_all - nn) {
                auto part = std::make_shared<std::vector<std::uint8_t>>(
                    std::move(out));
                const std::size_t pn = part->size();
                return std::make_tuple(
                    Slice<std::uint8_t>(part, 0, pn, pn),
                    new_error("io.ReadAll: output too large"));
            }
            out.insert(out.end(), chunk, chunk + nn);
        }
        if (!err.nil) {
            if (err.ident == -1) {
                break;
            }
            // io.ReadAll returns the bytes read before the error too.
            auto part = std::make_shared<std::vector<std::uint8_t>>(
                std::move(out));
            const std::size_t pn = part->size();
            return std::make_tuple(
                Slice<std::uint8_t>(part, 0, pn, pn), err);
        }
        if (n == 0) {
            break;
        }
    }
    auto buf = std::make_shared<std::vector<std::uint8_t>>(std::move(out));
    const std::size_t n = buf->size();
    return std::make_tuple(Slice<std::uint8_t>(buf, 0, n, n), Error{});
}

// io.WriteString over any sink.
template <typename Dst>
inline std::tuple<std::int64_t, Error> io_write_string(Dst* w,
                                                       const std::string& s) {
    return io_write_raw(w, s.data(), s.size());
}

// fmt.Fprint and friends over a fan-out writer.
template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprint(IoMultiWriter* w,
                                                  const Args&... args) {
    return io_multi_writer_write_string(w, sprint(args...));
}

template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprintln(IoMultiWriter* w,
                                                    const Args&... args) {
    return io_multi_writer_write_string(w, sprintln(args...));
}

template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprintf(IoMultiWriter* w,
                                                   const std::string& fmt,
                                                   const Args&... args) {
    return io_multi_writer_write_string(w, sprintf(fmt, args...));
}

} // namespace gocpp

#endif // GOCPP_STD_IO_IO_COMPOSE_HPP
