// streaming ascii85 encoder and decoder for c++ emitted by the go to c++
// compiler. the encoder groups four source bytes at a time and uses the
// all-zero 'z' shortcut, and the decoder buffers the source once and runs the
// existing one-shot decode with the final flush set, then serves the decoded
// bytes before its sticky error.

#pragma once

#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace gocpp {

// --------------------------------------------------------------- encoder

struct Ascii85Writer {
    IoWriteFn sink;
    std::vector<std::uint8_t> pending;
};

inline Ascii85Writer* ascii85_new_encoder(IoWriteFn sink) {
    Ascii85Writer* w = new Ascii85Writer();
    w->sink = std::move(sink);
    return w;
}

template <typename W>
inline Ascii85Writer* ascii85_new_encoder(W* sink) {
    return ascii85_new_encoder(io_writer_fn(sink));
}

inline std::tuple<std::int64_t, Error> ascii85_writer_flush(
    Ascii85Writer* w) {
    const std::size_t n = w->pending.size();
    if (n == 0) {
        return std::make_tuple(std::int64_t(0), Error{});
    }
    auto src_buf = std::make_shared<std::vector<std::uint8_t>>(w->pending);
    Slice<std::uint8_t> src(src_buf, 0, n, n);
    const std::size_t want = static_cast<std::size_t>(
        ascii85_max_encoded_len(static_cast<std::int64_t>(n)));
    auto dst_buf = std::make_shared<std::vector<std::uint8_t>>(want, 0);
    Slice<std::uint8_t> dst(dst_buf, 0, want, want);
    const std::int64_t wrote = ascii85_encode(dst, src);
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(wrote));
    std::size_t i = 0;
    while (i < bytes.size()) {
        bytes[i] = static_cast<std::uint8_t>((*dst_buf)[i]);
        i += 1;
    }
    w->pending.clear();
    return w->sink(bytes.data(), bytes.size());
}

inline std::tuple<std::int64_t, Error> ascii85_writer_write(
    Ascii85Writer* w, Slice<std::uint8_t> p) {
    if (w == nullptr) {
        panic("runtime error: invalid memory address or nil pointer "
              "dereference");
    }
    if (p.buf == nullptr || p.len == 0) {
        return std::make_tuple(std::int64_t(0), Error{});
    }
    std::int64_t consumed = 0;
    std::size_t i = 0;
    while (i < p.len) {
        w->pending.push_back(p[i]);
        consumed += 1;
        i += 1;
        if (w->pending.size() == 4) {
            auto [n, err] = ascii85_writer_flush(w);
            (void)n;
            if (!err.nil) {
                return std::make_tuple(consumed, err);
            }
        }
    }
    return std::make_tuple(consumed, Error{});
}

inline Error ascii85_writer_close(Ascii85Writer* w) {
    if (w == nullptr) {
        panic("runtime error: invalid memory address or nil pointer "
              "dereference");
    }
    if (w->pending.empty()) {
        return Error{};
    }
    return std::get<1>(ascii85_writer_flush(w));
}

inline std::tuple<std::int64_t, Error> io_write_raw(Ascii85Writer* w,
                                                    const void* data,
                                                    std::size_t len) {
    auto buf = std::make_shared<std::vector<std::uint8_t>>(
        static_cast<const std::uint8_t*>(data),
        static_cast<const std::uint8_t*>(data) + len);
    Slice<std::uint8_t> p(buf, 0, len, len);
    return ascii85_writer_write(w, p);
}

// --------------------------------------------------------------- decoder

struct Ascii85Reader {
    IoReadFn source;
    std::shared_ptr<std::vector<std::uint8_t>> out;
    std::size_t pos = 0;
    Error err;
    bool loaded = false;
};

inline Ascii85Reader* ascii85_new_decoder(IoReadFn source) {
    Ascii85Reader* r = new Ascii85Reader();
    r->source = std::move(source);
    r->out = std::make_shared<std::vector<std::uint8_t>>();
    return r;
}

template <typename R>
inline Ascii85Reader* ascii85_new_decoder(R* source) {
    return ascii85_new_decoder(io_reader_fn(source));
}

inline void ascii85_reader_load(Ascii85Reader* r) {
    std::vector<std::uint8_t> all;
    std::uint8_t chunk[8192];
    for (;;) {
        auto [n, err] = r->source(chunk, sizeof(chunk));
        if (n < 0 || static_cast<std::uint64_t>(n) > sizeof(chunk)) {
            if (r->err.is_nil()) {
                r->err = err.nil ? new_error("invalid read result") : err;
            }
            break;
        }
        if (n > 0) {
            all.insert(all.end(), chunk, chunk + static_cast<std::size_t>(n));
        }
        if (!err.nil) {
            if (err.ident != -1 && r->err.is_nil()) {
                r->err = err;
            }
            break;
        }
        if (n == 0) {
            break;
        }
    }
    auto src_buf = std::make_shared<std::vector<std::uint8_t>>(
        std::move(all));
    Slice<std::uint8_t> src(src_buf, 0, src_buf->size(), src_buf->size());
    const std::size_t cap = static_cast<std::size_t>(
        (static_cast<std::int64_t>(src_buf->size()) + 3) / 4 * 5 + 4);
    auto dst_buf = std::make_shared<std::vector<std::uint8_t>>(cap, 0);
    Slice<std::uint8_t> dst(dst_buf, 0, cap, cap);
    auto [n, used, err] = ascii85_decode(dst, src, true);
    (void)used;
    *r->out = std::vector<std::uint8_t>(
        dst_buf->begin(),
        dst_buf->begin() + static_cast<std::ptrdiff_t>(n));
    if (!err.nil) {
        r->err = err;
    }
    r->loaded = true;
}

inline std::tuple<std::int64_t, Error> ascii85_reader_read(
    Ascii85Reader* r, Slice<std::uint8_t> p) {
    if (r == nullptr) {
        panic("runtime error: invalid memory address or nil pointer "
              "dereference");
    }
    if (p.buf == nullptr || p.len == 0) {
        return std::make_tuple(std::int64_t(0), Error{});
    }
    if (!r->loaded) {
        ascii85_reader_load(r);
    }
    std::size_t n = 0;
    while (n < p.len && r->pos < r->out->size()) {
        p[n] = (*r->out)[r->pos];
        n += 1;
        r->pos += 1;
    }
    if (n > 0) {
        return std::make_tuple(static_cast<std::int64_t>(n), Error{});
    }
    if (!r->err.is_nil()) {
        return std::make_tuple(std::int64_t(0), r->err);
    }
    return std::make_tuple(std::int64_t(0), io_eof());
}

inline std::tuple<std::int64_t, Error> io_read_raw(Ascii85Reader* r,
                                                   void* data,
                                                   std::size_t len) {
    auto buf = std::make_shared<std::vector<std::uint8_t>>(len);
    Slice<std::uint8_t> p(buf, 0, len, len);
    auto [n, err] = ascii85_reader_read(r, p);
    if (n > 0) {
        std::memcpy(data, buf->data(), static_cast<std::size_t>(n));
    }
    return std::make_tuple(n, err);
}

template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprint(Ascii85Writer* w,
                                                  const Args&... args) {
    const std::string text = sprint(args...);
    return io_write_raw(w, text.data(), text.size());
}

template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprintln(Ascii85Writer* w,
                                                    const Args&... args) {
    const std::string text = sprintln(args...);
    return io_write_raw(w, text.data(), text.size());
}

template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprintf(Ascii85Writer* w,
                                                   const std::string& fmt,
                                                   const Args&... args) {
    const std::string text = sprintf(fmt, args...);
    return io_write_raw(w, text.data(), text.size());
}

inline void write_value(std::ostream& out, const Ascii85Writer&) {
    out << "{}";
}

inline void write_value(std::ostream& out, const Ascii85Reader&) {
    out << "{}";
}

} // namespace gocpp
