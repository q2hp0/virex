// cipher.StreamReader and cipher.StreamWriter for c++ emitted by the go to c++
// compiler. go declares these as plain structs with exported fields and value
// receiver methods, so users create them with literals such as
//
//   r := cipher.StreamReader{R: src, S: stream}
//   w := &cipher.StreamWriter{W: &buf, S: stream}
//
// the c++ structs hold the stream state by shared pointer and the source or
// sink as a callable, so a value copy still sees the same cipher state and the
// same underlying stream, exactly as two copies of a go value share the S and
// R/W interface values. helpers are overloaded for values and pointers so both
// literal forms work with io.ReadAll, io.Copy, io.WriteString and fmt.Fprintf.
//
// a reader passes the underlying Read result straight through and XORs only
// the bytes actually read, so an EOF returned with data is preserved. a writer
// XORs into a scratch buffer before handing it to the sink, and turns a short
// write without an error into io.ErrShortWrite as go does.

#pragma once

#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace gocpp {

// --------------------------------------------------------------- values

struct CipherStreamReader {
    CipherStream stream;
    IoReadFn source;
};

struct CipherStreamWriter {
    CipherStream stream;
    IoWriteFn sink;
    // mirror go's exported but unused Err field, so a literal can set it.
    Error err;
};

// the factories build a value; &T{...} in go source becomes heap_new(factory)
// in the emitted c++, giving the pointer overloads below their receiver.
inline CipherStreamReader cipher_make_stream_reader(IoReadFn source,
                                                    CipherStream stream) {
    CipherStreamReader r;
    r.source = std::move(source);
    r.stream = stream;
    return r;
}

template <typename R>
inline CipherStreamReader cipher_make_stream_reader(R* source,
                                                    CipherStream stream) {
    return cipher_make_stream_reader(io_reader_fn(source), stream);
}

inline CipherStreamWriter cipher_make_stream_writer(IoWriteFn sink,
                                                    CipherStream stream,
                                                    Error err = Error{}) {
    CipherStreamWriter w;
    w.sink = std::move(sink);
    w.stream = stream;
    w.err = err;
    return w;
}

template <typename W>
inline CipherStreamWriter cipher_make_stream_writer(W* sink,
                                                    CipherStream stream,
                                                    Error err = Error{}) {
    return cipher_make_stream_writer(io_writer_fn(sink), stream, err);
}

// --------------------------------------------------------------- reader

inline std::tuple<std::int64_t, Error> cipher_stream_reader_read(
    CipherStreamReader* r, Slice<std::uint8_t> p) {
    if (r == nullptr) {
        panic("runtime error: invalid memory address or nil pointer "
              "dereference");
    }
    if (!r->source) {
        panic("runtime error: invalid memory address or nil pointer "
              "dereference");
    }
    if (p.buf == nullptr || p.len == 0) {
        return r->source(nullptr, 0);
    }
    std::uint8_t* data = p.buf->data() + p.off;
    auto [n, err] = r->source(data, p.len);
    if (n < 0 || static_cast<std::uint64_t>(n) > p.len) {
        if (err.nil) {
            err = new_error("invalid read result");
        }
        return std::make_tuple(std::int64_t(0), err);
    }
    if (n > 0) {
        Slice<std::uint8_t> part(p.buf, p.off,
                                 static_cast<std::size_t>(n), p.len);
        cipher_stream_xor_key_stream(r->stream, part, part);
    }
    return std::make_tuple(n, err);
}

// go's Read receiver is a value, so a value call works on a copy of the
// struct. the copy shares both the cipher state and the underlying source.
inline std::tuple<std::int64_t, Error> cipher_stream_reader_read(
    CipherStreamReader r, Slice<std::uint8_t> p) {
    return cipher_stream_reader_read(&r, p);
}

inline std::tuple<std::int64_t, Error> io_read_raw(CipherStreamReader* r,
                                                   void* data,
                                                   std::size_t len) {
    auto buf = std::make_shared<std::vector<std::uint8_t>>(len);
    Slice<std::uint8_t> p(buf, 0, len, len);
    auto [n, err] = cipher_stream_reader_read(r, p);
    if (n > 0) {
        std::memcpy(data, buf->data(), static_cast<std::size_t>(n));
    }
    return std::make_tuple(n, err);
}

inline std::tuple<std::int64_t, Error> io_read_raw(CipherStreamReader r,
                                                   void* data,
                                                   std::size_t len) {
    return io_read_raw(&r, data, len);
}

// io.ReadAll's generic overload takes a pointer, so values need their own.
inline std::tuple<Slice<std::uint8_t>, Error> io_read_all(CipherStreamReader r) {
    return io_read_all(&r);
}

// --------------------------------------------------------------- writer

inline std::tuple<std::int64_t, Error> cipher_stream_writer_write(
    CipherStreamWriter* w, Slice<std::uint8_t> p) {
    if (w == nullptr) {
        panic("runtime error: invalid memory address or nil pointer "
              "dereference");
    }
    if (!w->sink) {
        panic("runtime error: invalid memory address or nil pointer "
              "dereference");
    }
    if (p.buf == nullptr || p.len == 0) {
        return w->sink(nullptr, 0);
    }
    auto buf = std::make_shared<std::vector<std::uint8_t>>(p.len, 0);
    Slice<std::uint8_t> dst(buf, 0, p.len, p.len);
    cipher_stream_xor_key_stream(w->stream, dst, p);
    auto [n, err] = w->sink(buf->data(), p.len);
    if (n < 0 || static_cast<std::uint64_t>(n) > p.len) {
        if (err.nil) {
            err = new_error("io: short write");
        }
        n = std::int64_t(0);
        return std::make_tuple(n, err);
    }
    if (n != static_cast<std::int64_t>(p.len) && err.is_nil()) {
        err = new_error("io: short write");
    }
    return std::make_tuple(n, err);
}

inline std::tuple<std::int64_t, Error> cipher_stream_writer_write(
    CipherStreamWriter w, Slice<std::uint8_t> p) {
    return cipher_stream_writer_write(&w, p);
}

inline Error cipher_stream_writer_close(CipherStreamWriter* w) {
    if (w == nullptr) {
        panic("runtime error: invalid memory address or nil pointer "
              "dereference");
    }
    // go's Close closes the sink only when it implements io.Closer. the
    // concrete handles used here do not, so this is a no-op.
    return Error{};
}

inline Error cipher_stream_writer_close(CipherStreamWriter w) {
    return cipher_stream_writer_close(&w);
}

inline std::tuple<std::int64_t, Error> io_write_raw(CipherStreamWriter* w,
                                                    const void* data,
                                                    std::size_t len) {
    auto buf = std::make_shared<std::vector<std::uint8_t>>(
        static_cast<const std::uint8_t*>(data),
        static_cast<const std::uint8_t*>(data) + len);
    Slice<std::uint8_t> p(buf, 0, len, len);
    return cipher_stream_writer_write(w, p);
}

inline std::tuple<std::int64_t, Error> io_write_raw(CipherStreamWriter w,
                                                    const void* data,
                                                    std::size_t len) {
    return io_write_raw(&w, data, len);
}

inline std::tuple<std::int64_t, Error> io_write_string(CipherStreamWriter w,
                                                       const std::string& s) {
    return io_write_string(&w, s);
}

template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprint(CipherStreamWriter* w,
                                                  const Args&... args) {
    const std::string text = sprint(args...);
    return io_write_raw(w, text.data(), text.size());
}

template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprint(CipherStreamWriter w,
                                                  const Args&... args) {
    return fmt_fprint(&w, args...);
}

template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprintln(CipherStreamWriter* w,
                                                    const Args&... args) {
    const std::string text = sprintln(args...);
    return io_write_raw(w, text.data(), text.size());
}

template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprintln(CipherStreamWriter w,
                                                    const Args&... args) {
    return fmt_fprintln(&w, args...);
}

template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprintf(CipherStreamWriter* w,
                                                   const std::string& fmt,
                                                   const Args&... args) {
    const std::string text = sprintf(fmt, args...);
    return io_write_raw(w, text.data(), text.size());
}

template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprintf(CipherStreamWriter w,
                                                   const std::string& fmt,
                                                   const Args&... args) {
    return fmt_fprintf(&w, fmt, args...);
}

// io.Copy with either side a value handle. the generic pointer-pair overload
// stays in force for the usual case, so these only add the value shapes.
template <typename Src>
inline std::tuple<std::int64_t, Error> io_copy(CipherStreamWriter w, Src* src) {
    return io_copy(&w, src);
}

template <typename Dst>
inline std::tuple<std::int64_t, Error> io_copy(Dst* dst, CipherStreamReader r) {
    return io_copy(dst, &r);
}

inline std::tuple<std::int64_t, Error> io_copy(CipherStreamWriter w,
                                               CipherStreamReader r) {
    return io_copy(&w, &r);
}

inline void write_value(std::ostream& out, const CipherStreamReader&) {
    out << "{}";
}

inline void write_value(std::ostream& out, const CipherStreamWriter&) {
    out << "{}";
}

} // namespace gocpp
