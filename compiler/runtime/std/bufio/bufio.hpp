#ifndef GOCPP_STD_BUFIO_BUFIO_HPP
#define GOCPP_STD_BUFIO_BUFIO_HPP

// bufio support for c++ emitted by the go to c++ compiler.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace gocpp {

// the bufio package errors are exported sentinels, so a program can compare a
// returned error against them by identity. fixed negative identities keep them
// distinct from io.EOF (-1) and the walk sentinels (-2, -3).
inline Error bufio_err_buffer_full() {
    Error e;
    e.nil = false;
    e.msg = "bufio: buffer full";
    e.ident = -4;
    return e;
}

inline Error bufio_err_invalid_unread_byte() {
    Error e;
    e.nil = false;
    e.msg = "bufio: invalid use of UnreadByte";
    e.ident = -5;
    return e;
}

inline Error bufio_err_invalid_unread_rune() {
    Error e;
    e.nil = false;
    e.msg = "bufio: invalid use of UnreadRune";
    e.ident = -6;
    return e;
}

inline Error bufio_err_negative_count() {
    Error e;
    e.nil = false;
    e.msg = "bufio: negative count";
    e.ident = -7;
    return e;
}

// the default buffer size matches go's bufio.defaultBufSize, so Buffered and
// Available report the same numbers as a real go program.
inline constexpr std::size_t bufio_buf_size = 4096;

struct BufReader {
    std::function<std::tuple<std::int64_t, Error>(void*, std::size_t)> read;
    // buf always holds exactly the buffered bytes; pos is the read index.
    std::string buf;
    std::size_t pos = 0;
    // size is the buffer capacity chosen by NewReaderSize, never below go's
    // minReadBufferSize of 16.
    std::size_t size = bufio_buf_size;
    bool eof = false;
    Error err;
    // width of the rune returned by the last ReadRune, so UnreadRune can step
    // back exactly one rune and nothing else.
    std::size_t last_rune = 0;
};

inline void bufio_reader_check(const BufReader* r) {
    if (r == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
}

template <typename T>
inline BufReader* bufio_new_reader(T* src) {
    if constexpr (std::is_same_v<T, OsFile>) {
        os_file_check(src);
    }
    if (src == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
    // NewReader is NewReaderSize(defaultBufSize), so a reader with at least
    // the default capacity is returned as-is, just like go's type assertion.
    if constexpr (std::is_same_v<T, BufReader>) {
        if (src->size >= bufio_buf_size) {
            return src;
        }
    }
    BufReader* r = new BufReader();
    r->read = [src](void* data, std::size_t len) {
        return io_read_raw(src, data, len);
    };
    return r;
}

// NewReaderSize clamps to go's minReadBufferSize, so a tiny request still
// buffers 16 bytes.
template <typename T>
inline BufReader* bufio_new_reader_size(T* src, std::int64_t size) {
    if constexpr (std::is_same_v<T, OsFile>) {
        os_file_check(src);
    }
    if (src == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
    if constexpr (std::is_same_v<T, BufReader>) {
        // go compares the requested size before clamping, so a non-positive
        // request always reuses an existing reader.
        if (size <= 0 || static_cast<std::uint64_t>(src->size)
                >= static_cast<std::uint64_t>(size)) {
            return src;
        }
    }
    BufReader* r = new BufReader();
    r->read = [src](void* data, std::size_t len) {
        return io_read_raw(src, data, len);
    };
    if (size < 16) {
        size = 16;
    }
    r->size = static_cast<std::size_t>(size);
    return r;
}

// fill compacts the consumed prefix, then tops the buffer up to its capacity.
// a true result means at least one byte was added; false means the source is
// exhausted or the buffer already holds a full unread chunk.
inline bool bufio_reader_fill(BufReader* r) {
    if (r->eof) {
        return false;
    }
    if (r->pos > 0) {
        r->buf.erase(0, r->pos);
        r->pos = 0;
    }
    if (r->buf.size() >= r->size) {
        return false;
    }
    const std::size_t want = r->size - r->buf.size();
    std::vector<std::uint8_t> chunk(want);
    auto [n, err] = r->read(chunk.data(), want);
    if (n > 0) {
        r->buf.append(reinterpret_cast<const char*>(chunk.data()),
                      static_cast<std::size_t>(n));
    }
    if (!err.nil) {
        r->eof = true;
        if (err.ident != -1) {
            r->err = err;
        }
    }
    return n > 0;
}

// the buffered error for a read that ran out of data, matching readErr().
inline Error bufio_reader_err(const BufReader* r) {
    return r->err.nil ? io_eof() : r->err;
}

inline std::tuple<std::string, Error> bufio_reader_read_string(
    BufReader* r, std::int64_t delim) {
    bufio_reader_check(r);
    r->last_rune = 0;
    const char d = static_cast<char>(delim);
    std::string out;
    while (true) {
        const std::size_t idx = r->buf.find(d, r->pos);
        if (idx != std::string::npos) {
            out.append(r->buf, r->pos, idx - r->pos + 1);
            r->pos = idx + 1;
            return std::make_tuple(out, Error{});
        }
        out.append(r->buf, r->pos, r->buf.size() - r->pos);
        r->pos = r->buf.size();
        if (!bufio_reader_fill(r)) {
            return std::make_tuple(out, bufio_reader_err(r));
        }
    }
}

inline std::tuple<Slice<std::uint8_t>, Error> bufio_reader_read_bytes(
    BufReader* r, std::int64_t delim) {
    auto [text, err] = bufio_reader_read_string(r, delim);
    return std::make_tuple(bytes_from_string(text), err);
}

inline std::tuple<std::uint8_t, Error> bufio_reader_read_byte(
    BufReader* r) {
    bufio_reader_check(r);
    r->last_rune = 0;
    while (r->pos >= r->buf.size()) {
        if (!bufio_reader_fill(r)) {
            return std::make_tuple(std::uint8_t(0), bufio_reader_err(r));
        }
    }
    return std::make_tuple(static_cast<std::uint8_t>(r->buf[r->pos++]),
                           Error{});
}

inline std::tuple<std::int32_t, std::int64_t, Error> bufio_reader_read_rune(
    BufReader* r) {
    bufio_reader_check(r);
    // a rune is at most four bytes, so top the buffer up to that much before
    // decoding. this keeps a rune split across a chunk boundary intact.
    while (r->buf.size() - r->pos < 4) {
        if (!bufio_reader_fill(r)) {
            break;
        }
    }
    if (r->pos >= r->buf.size()) {
        return std::make_tuple(std::int32_t(0), std::int64_t(0),
                               bufio_reader_err(r));
    }
    std::int64_t cp = 0;
    std::size_t width = decode_rune(r->buf, r->pos, cp);
    if (width == 0) {
        cp = 0xfffd;
        width = 1;
    }
    r->pos += width;
    r->last_rune = width;
    return std::make_tuple(static_cast<std::int32_t>(cp),
                           static_cast<std::int64_t>(width), Error{});
}

// ReadLine layers over ReadSlice, which is defined below.
inline std::tuple<Slice<std::uint8_t>, Error> bufio_reader_read_slice(
    BufReader* r, std::int64_t delim);

inline std::tuple<Slice<std::uint8_t>, bool, Error> bufio_reader_read_line(
    BufReader* r) {
    bufio_reader_check(r);
    auto [bytes, err] = bufio_reader_read_slice(r, '\n');
    std::string text = string_from_bytes(bytes);
    // a line longer than the buffer comes back in chunks, each one flagged as
    // a prefix, which is exactly how go's ReadLine layers over ReadSlice.
    if (!err.nil && err.ident == -4) {
        if (!text.empty() && text.back() == '\r') {
            text.pop_back();
        }
        return std::make_tuple(bytes_from_string(text), true, Error{});
    }
    if (text.empty() && !err.nil) {
        return std::make_tuple(bytes, false, err);
    }
    // ReadLine drops the end-of-line bytes: a lone \n, or a \r\n pair.
    if (!text.empty() && text.back() == '\n') {
        text.pop_back();
        if (!text.empty() && text.back() == '\r') {
            text.pop_back();
        }
    }
    return std::make_tuple(bytes_from_string(text), false, Error{});
}

inline std::tuple<Slice<std::uint8_t>, Error> bufio_reader_peek(
    BufReader* r, std::int64_t n) {
    bufio_reader_check(r);
    r->last_rune = 0;
    if (n < 0) {
        return std::make_tuple(Slice<std::uint8_t>(),
                               bufio_err_negative_count());
    }
    // go fills the buffer first, then reports ErrBufferFull together with the
    // bytes it managed to buffer.
    const std::size_t want = static_cast<std::size_t>(n);
    while (r->buf.size() - r->pos < want
           && r->buf.size() - r->pos < r->size) {
        if (!bufio_reader_fill(r)) {
            break;
        }
    }
    if (want > r->size) {
        return std::make_tuple(bytes_from_string(r->buf.substr(r->pos)),
                               bufio_err_buffer_full());
    }
    if (r->buf.size() - r->pos < want) {
        return std::make_tuple(bytes_from_string(r->buf.substr(r->pos)),
                               bufio_reader_err(r));
    }
    return std::make_tuple(
        bytes_from_string(r->buf.substr(r->pos, want)), Error{});
}

inline std::tuple<std::int64_t, Error> bufio_reader_read_raw(
    BufReader* r, void* data, std::size_t len) {
    bufio_reader_check(r);
    r->last_rune = 0;
    if (len == 0) {
        return std::make_tuple(std::int64_t(0), Error{});
    }
    // go reads straight into a large destination once the buffer is drained,
    // so Buffered stays zero for bulk copies.
    if (r->pos >= r->buf.size()) {
        if (r->eof || !r->err.nil) {
            return std::make_tuple(std::int64_t(0), bufio_reader_err(r));
        }
        if (len >= r->size) {
            return r->read(data, len);
        }
        if (!bufio_reader_fill(r)) {
            return std::make_tuple(std::int64_t(0), bufio_reader_err(r));
        }
    }
    const std::size_t avail = r->buf.size() - r->pos;
    const std::size_t n = avail < len ? avail : len;
    std::copy(r->buf.begin() + static_cast<std::ptrdiff_t>(r->pos),
              r->buf.begin() + static_cast<std::ptrdiff_t>(r->pos + n),
              static_cast<char*>(data));
    r->pos += n;
    return std::make_tuple(static_cast<std::int64_t>(n), Error{});
}

inline std::tuple<std::int64_t, Error> bufio_reader_read(
    BufReader* r, const Slice<std::uint8_t>& p) {
    if (p.len == 0) {
        bufio_reader_check(r);
        return std::make_tuple(std::int64_t(0), Error{});
    }
    return bufio_reader_read_raw(r, p.buf->data() + p.off, p.len);
}

inline std::int64_t bufio_reader_buffered(const BufReader* r) {
    bufio_reader_check(r);
    return static_cast<std::int64_t>(r->buf.size() - r->pos);
}

inline std::int64_t bufio_reader_size(const BufReader* r) {
    bufio_reader_check(r);
    return static_cast<std::int64_t>(r->size);
}

// ReadSlice returns the bytes up to and including the delimiter without
// copying past the buffer. the subset returns a copy, so the result stays
// valid after the next read, which is the stricter of the two behaviours.
inline std::tuple<Slice<std::uint8_t>, Error> bufio_reader_read_slice(
    BufReader* r, std::int64_t delim) {
    bufio_reader_check(r);
    r->last_rune = 0;
    const char d = static_cast<char>(delim);
    while (true) {
        const std::size_t idx = r->buf.find(d, r->pos);
        if (idx != std::string::npos) {
            auto out = bytes_from_string(r->buf.substr(r->pos, idx - r->pos + 1));
            r->pos = idx + 1;
            return std::make_tuple(out, Error{});
        }
        if (r->buf.size() - r->pos >= r->size) {
            auto out = bytes_from_string(r->buf.substr(r->pos));
            r->pos = r->buf.size();
            return std::make_tuple(out, bufio_err_buffer_full());
        }
        if (!bufio_reader_fill(r)) {
            auto out = bytes_from_string(r->buf.substr(r->pos));
            r->pos = r->buf.size();
            return std::make_tuple(out, bufio_reader_err(r));
        }
    }
}

inline std::tuple<std::int64_t, Error> bufio_reader_discard(
    BufReader* r, std::int64_t n) {
    bufio_reader_check(r);
    r->last_rune = 0;
    if (n < 0) {
        return std::make_tuple(std::int64_t(0),
                               bufio_err_negative_count());
    }
    if (n == 0) {
        return std::make_tuple(std::int64_t(0), Error{});
    }
    std::int64_t dropped = 0;
    while (dropped < n) {
        if (r->pos >= r->buf.size()) {
            if (!bufio_reader_fill(r)) {
                return std::make_tuple(dropped, bufio_reader_err(r));
            }
        }
        const std::size_t want = static_cast<std::size_t>(n - dropped);
        const std::size_t avail = r->buf.size() - r->pos;
        const std::size_t take = want < avail ? want : avail;
        r->pos += take;
        dropped += static_cast<std::int64_t>(take);
    }
    return std::make_tuple(dropped, Error{});
}

inline Error bufio_reader_unread_byte(BufReader* r) {
    bufio_reader_check(r);
    r->last_rune = 0;
    if (r->pos == 0) {
        return bufio_err_invalid_unread_byte();
    }
    r->pos -= 1;
    return Error{};
}

inline Error bufio_reader_unread_rune(BufReader* r) {
    bufio_reader_check(r);
    if (r->last_rune == 0) {
        return bufio_err_invalid_unread_rune();
    }
    r->pos -= r->last_rune;
    r->last_rune = 0;
    return Error{};
}

// scanner split modes. the built-in go functions are the only split values
// modelled, because a custom split function would need a second callback ABI.
inline constexpr int bufio_scan_lines = 0;
inline constexpr int bufio_scan_words = 1;
inline constexpr int bufio_scan_runes = 2;
inline constexpr int bufio_scan_bytes = 3;

struct Scanner {
    std::function<std::tuple<std::int64_t, Error>(void*, std::size_t)> read;
    std::string buf;
    std::size_t pos = 0;
    std::string token;
    Error err;
    bool eof = false;
    bool done = false;
    int split = bufio_scan_lines;
    // go caps a token at 64 KiB by default and reports ErrTooLong past it.
    std::size_t max_token = 64 * 1024;
};

inline void bufio_scanner_check(const Scanner* s) {
    if (s == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
}

template <typename T>
inline Scanner* bufio_new_scanner(T* src) {
    if constexpr (std::is_same_v<T, OsFile>) {
        os_file_check(src);
    }
    if (src == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
    Scanner* s = new Scanner();
    s->read = [src](void* data, std::size_t len) {
        return io_read_raw(src, data, len);
    };
    return s;
}

inline bool bufio_scanner_fill(Scanner* s) {
    if (s->eof) {
        return false;
    }
    if (s->pos > 0) {
        s->buf.erase(0, s->pos);
        s->pos = 0;
    }
    std::uint8_t chunk[bufio_buf_size];
    auto [n, err] = s->read(chunk, sizeof(chunk));
    if (!err.nil) {
        s->eof = true;
        if (err.ident != -1) {
            s->err = err;
        }
        return false;
    }
    s->buf.append(reinterpret_cast<const char*>(chunk),
                  static_cast<std::size_t>(n));
    return true;
}

inline bool bufio_space_char(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v'
        || c == '\f';
}

// ScanWords splits on unicode whitespace, so a latin-1 no-break space and the
// next-line character end a word just as they do in go.
inline bool bufio_space_rune(std::int64_t cp) {
    return cp == ' ' || cp == '\t' || cp == '\n' || cp == '\r' || cp == '\v'
        || cp == '\f' || cp == 0x85 || cp == 0xa0;
}

// reports whether the rune at `at` is whitespace and stores its byte width.
inline bool bufio_space_at(const std::string& s, std::size_t at,
                           std::size_t& width) {
    std::int64_t cp = 0;
    const std::size_t w = decode_rune(s, at, cp);
    if (w == 0) {
        width = 1;
        return false;
    }
    width = w;
    return bufio_space_rune(cp);
}

inline bool bufio_scanner_scan(Scanner* s) {
    bufio_scanner_check(s);
    if (s->done) {
        return false;
    }
    s->token.clear();
    while (true) {
        const std::size_t size = s->buf.size();
        const bool at_eof = s->eof;
        if (s->split == bufio_scan_lines) {
            const std::size_t idx = s->buf.find('\n', s->pos);
            if (idx != std::string::npos) {
                std::size_t end = idx;
                if (end > s->pos && s->buf[end - 1] == '\r') {
                    end -= 1;
                }
                s->token.assign(s->buf, s->pos, end - s->pos);
                s->pos = idx + 1;
                return true;
            }
            if (at_eof) {
                if (s->pos < size) {
                    std::size_t end = size;
                    if (end > s->pos && s->buf[end - 1] == '\r') {
                        end -= 1;
                    }
                    s->token.assign(s->buf, s->pos, end - s->pos);
                    s->pos = size;
                    return true;
                }
                s->done = true;
                return false;
            }
        } else if (s->split == bufio_scan_words) {
            while (s->pos < size) {
                std::size_t w = 0;
                if (!bufio_space_at(s->buf, s->pos, w)) {
                    break;
                }
                s->pos += w;
            }
            if (s->pos < size) {
                std::size_t end = s->pos;
                while (end < size) {
                    std::size_t w = 0;
                    if (bufio_space_at(s->buf, end, w)) {
                        break;
                    }
                    end += w;
                }
                if (end < size || at_eof) {
                    s->token.assign(s->buf, s->pos, end - s->pos);
                    s->pos = end;
                    return true;
                }
            } else if (at_eof) {
                s->done = true;
                return false;
            }
        } else if (s->split == bufio_scan_runes) {
            if (s->pos < size) {
                std::int64_t cp = 0;
                std::size_t width = decode_rune(s->buf, s->pos, cp);
                if (width == 0) {
                    cp = 0xfffd;
                    width = 1;
                }
                s->token = string_from_rune(cp);
                s->pos += width;
                return true;
            }
            if (at_eof) {
                s->done = true;
                return false;
            }
        } else {
            if (s->pos < size) {
                s->token.assign(1, s->buf[s->pos]);
                s->pos += 1;
                return true;
            }
            if (at_eof) {
                s->done = true;
                return false;
            }
        }
        if (at_eof) {
            s->done = true;
            return false;
        }
        if (s->buf.size() - s->pos > s->max_token) {
            s->err = new_error("bufio.Scanner: token too long");
            s->done = true;
            return false;
        }
        if (!bufio_scanner_fill(s) && !s->err.nil) {
            s->done = true;
            return false;
        }
    }
}

inline std::string bufio_scanner_text(const Scanner* s) {
    bufio_scanner_check(s);
    return s->token;
}

inline Slice<std::uint8_t> bufio_scanner_bytes(const Scanner* s) {
    bufio_scanner_check(s);
    return bytes_from_string(s->token);
}

inline Error bufio_scanner_err(const Scanner* s) {
    bufio_scanner_check(s);
    return s->err;
}

inline Scanner* bufio_scanner_split(Scanner* s, std::int64_t mode) {
    bufio_scanner_check(s);
    if (mode >= bufio_scan_lines && mode <= bufio_scan_bytes) {
        s->split = static_cast<int>(mode);
    }
    return s;
}

inline void bufio_scanner_buffer(Scanner* s, const Slice<std::uint8_t>& buf,
                                 std::int64_t max) {
    bufio_scanner_check(s);
    // the initial buffer is a hint only; the scanner grows on demand. the max
    // still bounds a single token, which is the observable half of Buffer.
    (void)buf;
    if (max > 0) {
        s->max_token = static_cast<std::size_t>(max);
    }
}

struct BufWriter {
    std::function<std::tuple<std::int64_t, Error>(const void*, std::size_t)> write;
    std::string buf;
    // size is the flush threshold chosen by NewWriterSize.
    std::size_t size = bufio_buf_size;
    Error err;
};

inline void bufio_writer_check(const BufWriter* w) {
    if (w == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
}

template <typename T>
inline BufWriter* bufio_new_writer(T* dst) {
    if constexpr (std::is_same_v<T, OsFile>) {
        os_file_check(dst);
    }
    if (dst == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
    // NewWriter is NewWriterSize(defaultBufSize), so a writer with at least
    // the default capacity is returned as-is.
    if constexpr (std::is_same_v<T, BufWriter>) {
        if (dst->size >= bufio_buf_size) {
            return dst;
        }
    }
    BufWriter* w = new BufWriter();
    w->write = [dst](const void* data, std::size_t len) {
        return io_write_raw(dst, data, len);
    };
    return w;
}

// NewWriterSize treats a non-positive size as the default, matching go.
template <typename T>
inline BufWriter* bufio_new_writer_size(T* dst, std::int64_t size) {
    if constexpr (std::is_same_v<T, OsFile>) {
        os_file_check(dst);
    }
    if (dst == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
    if constexpr (std::is_same_v<T, BufWriter>) {
        // go compares the requested size before defaulting non-positive sizes.
        if (size <= 0 || static_cast<std::uint64_t>(dst->size)
                >= static_cast<std::uint64_t>(size)) {
            return dst;
        }
    }
    BufWriter* w = new BufWriter();
    w->write = [dst](const void* data, std::size_t len) {
        return io_write_raw(dst, data, len);
    };
    if (size <= 0) {
        size = static_cast<std::int64_t>(bufio_buf_size);
    }
    w->size = static_cast<std::size_t>(size);
    return w;
}

inline Error bufio_writer_flush(BufWriter* w) {
    bufio_writer_check(w);
    if (!w->err.nil) {
        return w->err;
    }
    std::size_t off = 0;
    while (off < w->buf.size()) {
        auto [n, err] = w->write(w->buf.data() + off, w->buf.size() - off);
        if (!err.nil) {
            w->err = err;
            return err;
        }
        if (n <= 0) {
            w->err = new_error("bufio: short write");
            return w->err;
        }
        off += static_cast<std::size_t>(n);
    }
    w->buf.clear();
    return Error{};
}

// Write mirrors go's buffered writer: a large write into an empty buffer goes
// straight to the destination, otherwise the buffer is filled and flushed until
// the remaining bytes fit. This keeps Buffered() the same as go.
inline std::tuple<std::int64_t, Error> bufio_writer_write_raw(
    BufWriter* w, const void* data, std::size_t len) {
    bufio_writer_check(w);
    if (!w->err.nil) {
        return std::make_tuple(std::int64_t(0), w->err);
    }
    const char* p = static_cast<const char*>(data);
    std::size_t remaining = len;
    std::int64_t nn = 0;
    while (remaining > 0 && w->err.nil) {
        const std::size_t held = w->buf.size();
        const std::size_t avail = held < w->size ? w->size - held : 0;
        if (remaining <= avail) {
            break;
        }
        std::size_t n = 0;
        if (w->buf.empty()) {
            auto [wn, err] = w->write(p, remaining);
            n = wn > 0 ? static_cast<std::size_t>(wn) : 0;
            w->err = err;
            if (n == 0 && w->err.nil) {
                w->err = new_error("bufio: short write");
            }
        } else {
            w->buf.append(p, avail);
            n = avail;
            const Error ferr = bufio_writer_flush(w);
            if (!ferr.nil) {
                w->err = ferr;
            }
        }
        nn += static_cast<std::int64_t>(n);
        p += n;
        remaining -= n;
    }
    if (!w->err.nil) {
        return std::make_tuple(nn, w->err);
    }
    if (remaining > 0) {
        w->buf.append(p, remaining);
        nn += static_cast<std::int64_t>(remaining);
    }
    return std::make_tuple(nn, Error{});
}

inline std::tuple<std::int64_t, Error> bufio_writer_write(
    BufWriter* w, const Slice<std::uint8_t>& p) {
    if (p.len == 0) {
        bufio_writer_check(w);
        return std::make_tuple(std::int64_t(0), Error{});
    }
    return bufio_writer_write_raw(w, p.buf->data() + p.off, p.len);
}

inline std::tuple<std::int64_t, Error> bufio_writer_write_string(
    BufWriter* w, const std::string& s) {
    return bufio_writer_write_raw(w, s.data(), s.size());
}

inline std::int64_t bufio_writer_buffered(const BufWriter* w) {
    bufio_writer_check(w);
    return static_cast<std::int64_t>(w->buf.size());
}

inline std::int64_t bufio_writer_available(const BufWriter* w) {
    bufio_writer_check(w);
    const std::int64_t cap = static_cast<std::int64_t>(w->size);
    const std::int64_t held = static_cast<std::int64_t>(w->buf.size());
    return held < cap ? cap - held : 0;
}

inline std::int64_t bufio_writer_size(const BufWriter* w) {
    bufio_writer_check(w);
    return static_cast<std::int64_t>(w->size);
}

// bufio.ReadWriter pairs one reader and one writer, exactly like go's embedded
// struct. the compiler forwards every method to the matching half, so the
// runtime only needs the two handles.
struct BufReadWriter {
    BufReader* reader = nullptr;
    BufWriter* writer = nullptr;
};

inline void bufio_read_writer_check(const BufReadWriter* rw) {
    if (rw == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
}

inline BufReadWriter* bufio_new_read_writer(BufReader* r, BufWriter* w) {
    bufio_reader_check(r);
    bufio_writer_check(w);
    BufReadWriter* rw = new BufReadWriter();
    rw->reader = r;
    rw->writer = w;
    return rw;
}

} // namespace gocpp

#endif // GOCPP_STD_BUFIO_BUFIO_HPP
