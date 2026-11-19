// streaming base32 encoder and decoder for c++ emitted by the go to c++
// compiler. it follows the same handle shape as the streaming base64 layer:
// the encoder groups five source bytes at a time, and the decoder buffers the
// source once, strips \r and \n, and serves decoded bytes before its error.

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

struct Base32Writer {
    Base32Encoding enc;
    IoWriteFn sink;
    std::vector<std::uint8_t> pending;
};

inline Base32Writer* base32_new_encoder(const Base32Encoding* e,
                                        IoWriteFn sink) {
    Base32Writer* w = new Base32Writer();
    w->enc = *base32_require(e);
    w->sink = std::move(sink);
    return w;
}

template <typename W>
inline Base32Writer* base32_new_encoder(const Base32Encoding* e, W* sink) {
    return base32_new_encoder(e, io_writer_fn(sink));
}

inline std::tuple<std::int64_t, Error> base32_writer_flush(Base32Writer* w) {
    const std::size_t n = w->pending.size();
    if (n == 0) {
        return std::make_tuple(std::int64_t(0), Error{});
    }
    auto src_buf = std::make_shared<std::vector<std::uint8_t>>(w->pending);
    Slice<std::uint8_t> src(src_buf, 0, n, n);
    const std::size_t want = static_cast<std::size_t>(
        base32_encoded_len(w->enc, static_cast<std::int64_t>(n)));
    auto dst_buf = std::make_shared<std::vector<std::uint8_t>>(want, 0);
    Slice<std::uint8_t> dst(dst_buf, 0, want, want);
    base32_encode(w->enc, dst, src);
    std::vector<std::uint8_t> bytes(want);
    std::size_t i = 0;
    while (i < want) {
        bytes[i] = static_cast<std::uint8_t>((*dst_buf)[i]);
        i += 1;
    }
    w->pending.clear();
    return w->sink(bytes.data(), want);
}

inline std::tuple<std::int64_t, Error> base32_writer_write(
    Base32Writer* w, Slice<std::uint8_t> p) {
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
        if (w->pending.size() == 5) {
            auto [n, err] = base32_writer_flush(w);
            (void)n;
            if (!err.nil) {
                return std::make_tuple(consumed, err);
            }
        }
    }
    return std::make_tuple(consumed, Error{});
}

inline Error base32_writer_close(Base32Writer* w) {
    if (w == nullptr) {
        panic("runtime error: invalid memory address or nil pointer "
              "dereference");
    }
    if (w->pending.empty()) {
        return Error{};
    }
    return std::get<1>(base32_writer_flush(w));
}

inline std::tuple<std::int64_t, Error> io_write_raw(Base32Writer* w,
                                                    const void* data,
                                                    std::size_t len) {
    auto buf = std::make_shared<std::vector<std::uint8_t>>(
        static_cast<const std::uint8_t*>(data),
        static_cast<const std::uint8_t*>(data) + len);
    Slice<std::uint8_t> p(buf, 0, len, len);
    return base32_writer_write(w, p);
}

// --------------------------------------------------------------- decoder

struct Base32Reader {
    Base32Encoding enc;
    IoReadFn source;
    std::shared_ptr<std::vector<std::uint8_t>> out;
    std::size_t pos = 0;
    Error err;
    Error source_err;
    bool loaded = false;
    bool eof = false;
};

inline Base32Reader* base32_new_decoder(const Base32Encoding* e,
                                        IoReadFn source) {
    Base32Reader* r = new Base32Reader();
    r->enc = *base32_require(e);
    r->source = std::move(source);
    r->out = std::make_shared<std::vector<std::uint8_t>>();
    return r;
}

template <typename R>
inline Base32Reader* base32_new_decoder(const Base32Encoding* e, R* source) {
    return base32_new_decoder(e, io_reader_fn(source));
}

inline void base32_reader_load(Base32Reader* r) {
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
    const std::string text(all.begin(), all.end());
    auto decoded = base32_decode_string(r->enc, text);
    auto bytes = std::get<0>(decoded);
    r->err = std::get<1>(decoded);
    *r->out = std::vector<std::uint8_t>();
    if (bytes.buf != nullptr) {
        r->out->assign(
            bytes.buf->begin() + static_cast<std::ptrdiff_t>(bytes.off),
            bytes.buf->begin()
                + static_cast<std::ptrdiff_t>(bytes.off + bytes.len));
    }
    // go's streaming decoder turns a short final padded group into
    // io.ErrUnexpectedEOF, where the one-shot DecodeString reports a corrupt
    // byte. count only non-newline characters, as the decoder does.
    std::size_t clean = 0;
    std::size_t i = 0;
    while (i < all.size()) {
        if (all[i] != '\r' && all[i] != '\n') {
            clean += 1;
        }
        i += 1;
    }
    if (r->enc.pad != base32_no_padding && clean % 8 != 0
        && !r->err.is_nil() && r->err.msg.rfind(
            "illegal base32 data at input byte ", 0) == 0) {
        r->err = io_err_unexpected_eof();
    }
    if (r->err.is_nil() && !r->source_err.is_nil()) {
        r->err = r->source_err;
    }
    r->loaded = true;
}

inline std::tuple<std::int64_t, Error> base32_reader_read(Base32Reader* r,
                                                          Slice<std::uint8_t> p) {
    if (r == nullptr) {
        panic("runtime error: invalid memory address or nil pointer "
              "dereference");
    }
    if (p.buf == nullptr || p.len == 0) {
        return std::make_tuple(std::int64_t(0), Error{});
    }
    if (!r->loaded) {
        base32_reader_load(r);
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
    r->eof = true;
    return std::make_tuple(std::int64_t(0), io_eof());
}

inline std::tuple<std::int64_t, Error> io_read_raw(Base32Reader* r, void* data,
                                                   std::size_t len) {
    auto buf = std::make_shared<std::vector<std::uint8_t>>(len);
    Slice<std::uint8_t> p(buf, 0, len, len);
    auto [n, err] = base32_reader_read(r, p);
    if (n > 0) {
        std::memcpy(data, buf->data(), static_cast<std::size_t>(n));
    }
    return std::make_tuple(n, err);
}

template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprint(Base32Writer* w,
                                                  const Args&... args) {
    const std::string text = sprint(args...);
    return io_write_raw(w, text.data(), text.size());
}

template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprintln(Base32Writer* w,
                                                    const Args&... args) {
    const std::string text = sprintln(args...);
    return io_write_raw(w, text.data(), text.size());
}

template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprintf(Base32Writer* w,
                                                   const std::string& fmt,
                                                   const Args&... args) {
    const std::string text = sprintf(fmt, args...);
    return io_write_raw(w, text.data(), text.size());
}

inline void write_value(std::ostream& out, const Base32Writer&) { out << "{}"; }

inline void write_value(std::ostream& out, const Base32Reader&) { out << "{}"; }

} // namespace gocpp
