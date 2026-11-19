// streaming base64 encoder and decoder for c++ emitted by the go to c++
// compiler. the one-shot helpers live in gocpp_base64.hpp; these handles add
// the incremental io.WriteCloser and io.Reader shapes around them.
//
// the encoder buffers one or two source bytes until a full quantum is ready,
// then writes the encoded bytes to its sink. Close flushes the remainder using
// the encoding's padding mode, which also handles a NoPadding encoding with a
// short final quantum.
//
// the decoder buffers the source once, strips \r and \n like go's line
// filtering reader, and decodes one four-character quantum at a time. a short
// final quantum becomes io.ErrUnexpectedEOF for a padded encoding, matching go,
// while a NoPadding encoding decodes the fragment. corrupt input in a complete
// quantum keeps the one-shot helper's byte position.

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

struct Base64Writer {
    Base64Encoding enc;
    IoWriteFn sink;
    std::vector<std::uint8_t> pending;
};

inline Base64Writer* base64_new_encoder(const Base64Encoding* e,
                                        IoWriteFn sink) {
    Base64Writer* w = new Base64Writer();
    w->enc = *base64_require(e);
    w->sink = std::move(sink);
    return w;
}

template <typename W>
inline Base64Writer* base64_new_encoder(const Base64Encoding* e, W* sink) {
    return base64_new_encoder(e, io_writer_fn(sink));
}

// encode one pending quantum and send it to the sink. the number of bytes
// written depends on the encoding's padding mode.
inline std::tuple<std::int64_t, Error> base64_writer_flush(Base64Writer* w) {
    const std::size_t n = w->pending.size();
    if (n == 0) {
        return std::make_tuple(std::int64_t(0), Error{});
    }
    auto src_buf = std::make_shared<std::vector<std::uint8_t>>(w->pending);
    Slice<std::uint8_t> src(src_buf, 0, n, n);
    const std::size_t want = static_cast<std::size_t>(
        base64_encoded_len(w->enc, static_cast<std::int64_t>(n)));
    auto dst_buf = std::make_shared<std::vector<std::uint8_t>>(want, 0);
    Slice<std::uint8_t> dst(dst_buf, 0, want, want);
    base64_encode(w->enc, dst, src);
    std::vector<std::uint8_t> bytes(want);
    std::size_t i = 0;
    while (i < want) {
        bytes[i] = static_cast<std::uint8_t>((*dst_buf)[i]);
        i += 1;
    }
    w->pending.clear();
    return w->sink(bytes.data(), want);
}

inline std::tuple<std::int64_t, Error> base64_writer_write(
    Base64Writer* w, Slice<std::uint8_t> p) {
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
        if (w->pending.size() == 3) {
            auto [n, err] = base64_writer_flush(w);
            (void)n;
            if (!err.nil) {
                return std::make_tuple(consumed, err);
            }
        }
    }
    return std::make_tuple(consumed, Error{});
}

inline Error base64_writer_close(Base64Writer* w) {
    if (w == nullptr) {
        panic("runtime error: invalid memory address or nil pointer "
              "dereference");
    }
    if (w->pending.empty()) {
        return Error{};
    }
    return std::get<1>(base64_writer_flush(w));
}

inline std::tuple<std::int64_t, Error> io_write_raw(Base64Writer* w,
                                                    const void* data,
                                                    std::size_t len) {
    auto buf = std::make_shared<std::vector<std::uint8_t>>(
        static_cast<const std::uint8_t*>(data),
        static_cast<const std::uint8_t*>(data) + len);
    Slice<std::uint8_t> p(buf, 0, len, len);
    return base64_writer_write(w, p);
}

// --------------------------------------------------------------- decoder

struct Base64Reader {
    Base64Encoding enc;
    IoReadFn source;
    std::shared_ptr<std::vector<std::uint8_t>> filtered;
    std::shared_ptr<std::vector<std::uint8_t>> scratch;
    std::size_t pos = 0;
    std::vector<std::uint8_t> out;
    std::size_t out_pos = 0;
    Error err;
    Error source_err;
    bool loaded = false;
    bool eof = false;
};

inline Base64Reader* base64_new_decoder(const Base64Encoding* e,
                                        IoReadFn source) {
    Base64Reader* r = new Base64Reader();
    r->enc = *base64_require(e);
    r->source = std::move(source);
    r->filtered = std::make_shared<std::vector<std::uint8_t>>();
    r->scratch = std::make_shared<std::vector<std::uint8_t>>(3, 0);
    return r;
}

template <typename R>
inline Base64Reader* base64_new_decoder(const Base64Encoding* e, R* source) {
    return base64_new_decoder(e, io_reader_fn(source));
}

inline void base64_reader_load(Base64Reader* r) {
    std::vector<std::uint8_t> all;
    std::uint8_t chunk[8192];
    for (;;) {
        auto [n, err] = r->source(chunk, sizeof(chunk));
        if (n < 0 || static_cast<std::uint64_t>(n) > sizeof(chunk)) {
            if (r->source_err.is_nil()) {
                r->source_err = err.nil ? new_error("invalid read result") : err;
            }
            break;
        }
        if (n > 0) {
            all.insert(all.end(), chunk, chunk + static_cast<std::size_t>(n));
        }
        if (!err.nil) {
            if (err.ident != -1 && r->source_err.is_nil()) {
                r->source_err = err;
            }
            break;
        }
        if (n == 0) {
            break;
        }
    }
    // go's decoder strips \r and \n before counting quantums, so error
    // positions are measured in the filtered stream too.
    std::vector<std::uint8_t> clean;
    clean.reserve(all.size());
    std::size_t i = 0;
    while (i < all.size()) {
        if (all[i] != '\r' && all[i] != '\n') {
            clean.push_back(all[i]);
        }
        i += 1;
    }
    *r->filtered = std::move(clean);
    r->loaded = true;
}

// serve pending decoded bytes, then a pending error, then EOF.
inline std::tuple<std::int64_t, Error> base64_reader_serve(Base64Reader* r,
                                                           Slice<std::uint8_t> p) {
    std::size_t n = 0;
    while (n < p.len && r->out_pos < r->out.size()) {
        p[n] = r->out[r->out_pos];
        n += 1;
        r->out_pos += 1;
    }
    if (n > 0) {
        return std::make_tuple(static_cast<std::int64_t>(n), Error{});
    }
    // go's decoder keeps its error: every later Read reports it again.
    if (!r->err.is_nil()) {
        return std::make_tuple(std::int64_t(0), r->err);
    }
    if (r->eof) {
        return std::make_tuple(std::int64_t(0), io_eof());
    }
    return std::make_tuple(std::int64_t(0), Error{});
}

inline std::tuple<std::int64_t, Error> base64_reader_read(Base64Reader* r,
                                                          Slice<std::uint8_t> p) {
    if (r == nullptr) {
        panic("runtime error: invalid memory address or nil pointer "
              "dereference");
    }
    if (p.buf == nullptr || p.len == 0) {
        return std::make_tuple(std::int64_t(0), Error{});
    }
    if (!r->loaded) {
        base64_reader_load(r);
    }
    const std::size_t total = r->filtered->size();
    for (;;) {
        auto served = base64_reader_serve(r, p);
        if (std::get<0>(served) > 0 || !std::get<1>(served).is_nil()
            || r->eof) {
            return served;
        }
        if (r->pos + 4 <= total) {
            Slice<std::uint8_t> src(r->filtered, 0, total, total);
            Slice<std::uint8_t> dst(r->scratch, 0, 3, 3);
            const Base64Quantum q = base64_decode_quantum(
                r->enc, dst, 0, src, r->pos);
            std::size_t i = 0;
            while (i < static_cast<std::size_t>(q.n)) {
                r->out.push_back(static_cast<std::uint8_t>((*r->scratch)[i]));
                i += 1;
            }
            r->pos = q.si;
            if (!q.err.is_nil()) {
                r->err = q.err;
            }
            continue;
        }
        const std::size_t left = total - r->pos;
        if (left == 0) {
            r->eof = true;
            if (!r->source_err.is_nil()) {
                r->err = r->source_err;
            }
            continue;
        }
        if (r->enc.pad == base64_no_padding) {
            Slice<std::uint8_t> src(r->filtered, r->pos, left, total);
            Slice<std::uint8_t> dst(r->scratch, 0, 3, 3);
            auto [n, err] = base64_decode(r->enc, dst, src);
            std::size_t i = 0;
            while (i < static_cast<std::size_t>(n)) {
                r->out.push_back(static_cast<std::uint8_t>((*r->scratch)[i]));
                i += 1;
            }
            r->pos = total;
            if (!err.nil) {
                r->err = err;
            } else if (!r->source_err.is_nil()) {
                r->err = r->source_err;
            }
        } else {
            // a padded encoding never has a complete final quantum here, so
            // go reports unexpected EOF once the read side reaches the end.
            r->pos = total;
            r->err = io_err_unexpected_eof();
        }
        r->eof = true;
    }
}

inline std::tuple<std::int64_t, Error> io_read_raw(Base64Reader* r, void* data,
                                                   std::size_t len) {
    auto buf = std::make_shared<std::vector<std::uint8_t>>(len);
    Slice<std::uint8_t> p(buf, 0, len, len);
    auto [n, err] = base64_reader_read(r, p);
    if (n > 0) {
        std::memcpy(data, buf->data(), static_cast<std::size_t>(n));
    }
    return std::make_tuple(n, err);
}

// fmt and io.WriteString over an encoder go through its Write method.
template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprint(Base64Writer* w,
                                                  const Args&... args) {
    const std::string text = sprint(args...);
    return io_write_raw(w, text.data(), text.size());
}

template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprintln(Base64Writer* w,
                                                    const Args&... args) {
    const std::string text = sprintln(args...);
    return io_write_raw(w, text.data(), text.size());
}

template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprintf(Base64Writer* w,
                                                   const std::string& fmt,
                                                   const Args&... args) {
    const std::string text = sprintf(fmt, args...);
    return io_write_raw(w, text.data(), text.size());
}

inline void write_value(std::ostream& out, const Base64Writer&) { out << "{}"; }

inline void write_value(std::ostream& out, const Base64Reader&) { out << "{}"; }

} // namespace gocpp
