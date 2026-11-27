// gocpp_containers.hpp
//
// mutable standard library values that hold their own storage: strings.Builder,
// strings.Reader, strings.Replacer, bytes.Buffer, and bytes.Reader. they are
// small structs over std::string so the emitted c++ stays readable, and every
// method keeps go's observable behaviour: byte counts, error values, and the
// exact panic text where go panics.
//
// the file is included at the end of gocpp_std.hpp, so the slice, error, and
// printing layers above it are already available.

#ifndef GOCPP_CONTAINERS_HPP
#define GOCPP_CONTAINERS_HPP

namespace gocpp {

// ---------------------------------------------------------------- strings.Builder

struct StrBuilder {
    std::string buf;
};

inline void strings_builder_check(const StrBuilder* b) {
    if (b == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
}

inline std::tuple<std::int64_t, Error> strings_builder_write(
    StrBuilder& b, const Slice<std::uint8_t>& p) {
    const std::string text = string_from_bytes(p);
    b.buf += text;
    return std::make_tuple(static_cast<std::int64_t>(text.size()), Error{});
}

inline std::tuple<std::int64_t, Error> strings_builder_write_string(
    StrBuilder& b, const std::string& s) {
    b.buf += s;
    return std::make_tuple(static_cast<std::int64_t>(s.size()), Error{});
}

inline Error strings_builder_write_byte(StrBuilder& b, std::uint8_t c) {
    b.buf.push_back(static_cast<char>(c));
    return Error{};
}

inline std::tuple<std::int64_t, Error> strings_builder_write_rune(
    StrBuilder& b, std::int32_t r) {
    std::string out;
    append_rune(out, r);
    b.buf += out;
    return std::make_tuple(static_cast<std::int64_t>(out.size()), Error{});
}

inline std::string strings_builder_string(StrBuilder& b) {
    return b.buf;
}

inline std::int64_t strings_builder_len(StrBuilder& b) {
    return static_cast<std::int64_t>(b.buf.size());
}

inline std::int64_t strings_builder_cap(StrBuilder& b) {
    return static_cast<std::int64_t>(b.buf.capacity());
}

inline void strings_builder_reset(StrBuilder& b) {
    b.buf.clear();
}

inline void strings_builder_grow(StrBuilder& b, std::int64_t n) {
    if (n < 0) {
        panic(std::string("strings: negative Builder.Grow count"));
    }
    b.buf.reserve(b.buf.size() + static_cast<std::size_t>(n));
}

// the methods are declared on *Builder in go. a variable is addressable, so the
// emitter hands over the value; these forwarding overloads keep an explicit
// pointer receiver working too.
inline std::tuple<std::int64_t, Error> strings_builder_write(
    StrBuilder* b, const Slice<std::uint8_t>& p) {
    strings_builder_check(b);
    return strings_builder_write(*b, p);
}

inline std::tuple<std::int64_t, Error> strings_builder_write_string(
    StrBuilder* b, const std::string& s) {
    strings_builder_check(b);
    return strings_builder_write_string(*b, s);
}

inline Error strings_builder_write_byte(StrBuilder* b, std::uint8_t c) {
    strings_builder_check(b);
    return strings_builder_write_byte(*b, c);
}

inline std::tuple<std::int64_t, Error> strings_builder_write_rune(
    StrBuilder* b, std::int32_t r) {
    strings_builder_check(b);
    return strings_builder_write_rune(*b, r);
}

inline std::string strings_builder_string(StrBuilder* b) {
    strings_builder_check(b);
    return strings_builder_string(*b);
}

inline std::int64_t strings_builder_len(StrBuilder* b) {
    strings_builder_check(b);
    return strings_builder_len(*b);
}

inline std::int64_t strings_builder_cap(StrBuilder* b) {
    strings_builder_check(b);
    return strings_builder_cap(*b);
}

inline void strings_builder_reset(StrBuilder* b) {
    strings_builder_check(b);
    strings_builder_reset(*b);
}

inline void strings_builder_grow(StrBuilder* b, std::int64_t n) {
    strings_builder_check(b);
    strings_builder_grow(*b, n);
}

// forward declarations needed by WriteTo dispatch across reader/buffer types.
struct ByteBuffer;
inline std::tuple<std::int64_t, Error> bytes_buffer_write_string(ByteBuffer& b, const std::string& s);
inline std::tuple<std::int64_t, Error> bytes_buffer_write_string(ByteBuffer* b, const std::string& s);

// ---------------------------------------------------------------- strings.Reader

// a reader over a string. i is the next byte to read and prev remembers how far
// the last rune read advanced, so UnreadRune can step back exactly one rune.
struct StrReader {
    std::string s;
    std::int64_t i = 0;
    // index of the rune returned by the most recent ReadRune, or -1.
    std::int64_t prev = -1;
    bool is_bytes = false;
};

inline void strings_reader_check(const StrReader* r) {
    if (r == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
}

inline StrReader* strings_new_reader(const std::string& s) {
    StrReader* r = new StrReader();
    r->s = s;
    return r;
}

inline std::int64_t strings_reader_len(StrReader* r) {
    strings_reader_check(r);
    return static_cast<std::int64_t>(r->s.size()) - r->i;
}

inline std::int64_t strings_reader_size(StrReader* r) {
    strings_reader_check(r);
    return static_cast<std::int64_t>(r->s.size());
}

inline void strings_reader_reset(StrReader* r, const std::string& s) {
    strings_reader_check(r);
    r->s = s;
    r->i = 0;
    r->prev = -1;
}

inline std::tuple<std::int64_t, Error> strings_reader_read(
    StrReader* r, const Slice<std::uint8_t>& p) {
    strings_reader_check(r);
    r->prev = -1;
    const std::int64_t remain =
        static_cast<std::int64_t>(r->s.size()) - r->i;
    if (remain <= 0) {
        return std::make_tuple(std::int64_t(0), io_eof());
    }
    std::int64_t n = static_cast<std::int64_t>(p.len);
    if (n > remain) {
        n = remain;
    }
    std::int64_t k = 0;
    while (k < n) {
        p[static_cast<std::size_t>(k)] =
            static_cast<std::uint8_t>(r->s[static_cast<std::size_t>(r->i + k)]);
        k += 1;
    }
    r->i += n;
    return std::make_tuple(n, Error{});
}

inline std::tuple<std::uint8_t, Error> strings_reader_read_byte(StrReader* r) {
    strings_reader_check(r);
    r->prev = -1;
    if (r->i >= static_cast<std::int64_t>(r->s.size())) {
        return std::make_tuple(std::uint8_t(0), io_eof());
    }
    const std::uint8_t c =
        static_cast<std::uint8_t>(r->s[static_cast<std::size_t>(r->i)]);
    r->i += 1;
    return std::make_tuple(c, Error{});
}

inline std::tuple<std::int32_t, std::int64_t, Error> strings_reader_read_rune(
    StrReader* r) {
    strings_reader_check(r);
    if (r->i >= static_cast<std::int64_t>(r->s.size())) {
        r->prev = -1;
        return std::make_tuple(std::int32_t(0), std::int64_t(0), io_eof());
    }
    std::int64_t cp = 0;
    std::size_t w = decode_rune(r->s, static_cast<std::size_t>(r->i), cp);
    if (w == 0) {
        cp = 0xfffd;
        w = 1;
    }
    r->prev = r->i;
    r->i += static_cast<std::int64_t>(w);
    return std::make_tuple(static_cast<std::int32_t>(cp),
                           static_cast<std::int64_t>(w), Error{});
}

inline Error strings_reader_unread_byte(StrReader* r) {
    strings_reader_check(r);
    if (r->i <= 0) {
        return new_error(r->is_bytes
            ? std::string("bytes.Reader.UnreadByte: at beginning of slice")
            : std::string("strings.Reader.UnreadByte: at beginning of string"));
    }
    r->prev = -1;
    r->i -= 1;
    return Error{};
}

inline Error strings_reader_unread_rune(StrReader* r) {
    strings_reader_check(r);
    if (r->i <= 0) {
        return new_error(r->is_bytes
            ? std::string("bytes.Reader.UnreadRune: at beginning of slice")
            : std::string("strings.Reader.UnreadRune: at beginning of string"));
    }
    if (r->prev < 0) {
        return new_error(r->is_bytes
            ? std::string("bytes.Reader.UnreadRune: previous operation was "
                          "not ReadRune")
            : std::string("strings.Reader.UnreadRune: previous operation was "
                          "not ReadRune"));
    }
    r->i = r->prev;
    r->prev = -1;
    return Error{};
}

inline std::tuple<std::int64_t, Error> strings_reader_read_at(
    StrReader* r, const Slice<std::uint8_t>& p, std::int64_t off) {
    strings_reader_check(r);
    if (off < 0) {
        return std::make_tuple(std::int64_t(0),
                               new_error("strings.Reader.ReadAt: negative "
                                         "offset"));
    }
    const std::int64_t size = static_cast<std::int64_t>(r->s.size());
    if (off >= size) {
        return std::make_tuple(std::int64_t(0), io_eof());
    }
    std::int64_t n = static_cast<std::int64_t>(p.len);
    if (off + n > size) {
        n = size - off;
    }
    std::int64_t k = 0;
    while (k < n) {
        p[static_cast<std::size_t>(k)] = static_cast<std::uint8_t>(
            r->s[static_cast<std::size_t>(off + k)]);
        k += 1;
    }
    if (n < static_cast<std::int64_t>(p.len)) {
        return std::make_tuple(n, io_eof());
    }
    return std::make_tuple(n, Error{});
}

inline std::tuple<std::int64_t, Error> strings_reader_seek(
    StrReader* r, std::int64_t offset, std::int64_t whence) {
    strings_reader_check(r);
    const std::int64_t size = static_cast<std::int64_t>(r->s.size());
    std::int64_t abs = 0;
    if (whence == 0) {
        abs = offset;
    } else if (whence == 1) {
        abs = r->i + offset;
    } else if (whence == 2) {
        abs = size + offset;
    } else {
        return std::make_tuple(std::int64_t(0),
                               new_error("strings.Reader.Seek: invalid whence"));
    }
    if (abs < 0) {
        return std::make_tuple(std::int64_t(0),
                               new_error("strings.Reader.Seek: negative "
                                         "position"));
    }
    r->i = abs;
    r->prev = -1;
    return std::make_tuple(abs, Error{});
}

inline std::tuple<std::int64_t, Error> strings_reader_write_to_file(
    StrReader* r, OsFile* w) {
    strings_reader_check(r);
    const std::string rest = r->s.substr(static_cast<std::size_t>(r->i));
    auto [n, err] = os_file_write_string(w, rest);
    if (!err.nil) {
        return std::make_tuple(n, err);
    }
    r->i = static_cast<std::int64_t>(r->s.size());
    return std::make_tuple(n, Error{});
}

inline std::tuple<std::int64_t, Error> strings_reader_write_to_writer(
    StrReader* r, BufWriter* w) {
    strings_reader_check(r);
    const std::string rest = r->s.substr(static_cast<std::size_t>(r->i));
    auto [n, err] = bufio_writer_write_string(w, rest);
    if (!err.nil) {
        return std::make_tuple(n, err);
    }
    r->i = static_cast<std::int64_t>(r->s.size());
    return std::make_tuple(n, Error{});
}

inline std::tuple<std::int64_t, Error> strings_reader_write_to(
    StrReader* r, StrBuilder* w) {
    strings_reader_check(r);
    const std::string rest = r->s.substr(static_cast<std::size_t>(r->i));
    auto [n, err] = strings_builder_write_string(w, rest);
    if (!err.nil) {
        return std::make_tuple(n, err);
    }
    r->i = static_cast<std::int64_t>(r->s.size());
    return std::make_tuple(n, Error{});
}

inline std::tuple<std::int64_t, Error> strings_reader_write_to(
    StrReader* r, ByteBuffer* w) {
    strings_reader_check(r);
    const std::string rest = r->s.substr(static_cast<std::size_t>(r->i));
    auto [n, err] = bytes_buffer_write_string(w, rest);
    if (!err.nil) {
        return std::make_tuple(n, err);
    }
    r->i = static_cast<std::int64_t>(r->s.size());
    return std::make_tuple(n, Error{});
}

inline std::tuple<std::int64_t, Error> strings_reader_write_to(
    StrReader* r, OsFile* w) {
    return strings_reader_write_to_file(r, w);
}

inline std::tuple<std::int64_t, Error> strings_reader_write_to(
    StrReader* r, BufWriter* w) {
    return strings_reader_write_to_writer(r, w);
}

inline std::tuple<std::int64_t, Error> strings_reader_write_to(
    StrReader* r, const Any& w) {
    strings_reader_check(r);
    // try common concrete writer types
    if (w.holds<StrBuilder*>()) {
        return strings_reader_write_to(r, any_assert<StrBuilder*>(w));
    }
    if (w.holds<ByteBuffer*>()) {
        return strings_reader_write_to(r, any_assert<ByteBuffer*>(w));
    }
    if (w.holds<OsFile*>()) {
        return strings_reader_write_to(r, any_assert<OsFile*>(w));
    }
    if (w.holds<BufWriter*>()) {
        return strings_reader_write_to(r, any_assert<BufWriter*>(w));
    }
    // fallback: write via io_write_raw if possible - not generally supported
    return std::make_tuple(std::int64_t(0),
                           new_error("strings.Reader.WriteTo: unsupported writer type"));
}

// ---------------------------------------------------------------- bytes.Reader

// bytes.Reader has the same shape as strings.Reader, so the storage is shared
// and the bytes_reader_* names forward to the string implementation.
using ByteReader = StrReader;

inline ByteReader* bytes_new_reader(const Slice<std::uint8_t>& b) {
    ByteReader* r = new ByteReader();
    r->s = string_from_bytes(b);
    r->is_bytes = true;
    return r;
}

inline std::tuple<std::int64_t, Error> bytes_reader_read(
    ByteReader* r, const Slice<std::uint8_t>& p) {
    return strings_reader_read(r, p);
}

inline std::tuple<std::uint8_t, Error> bytes_reader_read_byte(ByteReader* r) {
    return strings_reader_read_byte(r);
}

inline std::tuple<std::int32_t, std::int64_t, Error> bytes_reader_read_rune(
    ByteReader* r) {
    return strings_reader_read_rune(r);
}

inline Error bytes_reader_unread_byte(ByteReader* r) {
    return strings_reader_unread_byte(r);
}

inline Error bytes_reader_unread_rune(ByteReader* r) {
    return strings_reader_unread_rune(r);
}

inline std::tuple<std::int64_t, Error> bytes_reader_read_at(
    ByteReader* r, const Slice<std::uint8_t>& p, std::int64_t off) {
    return strings_reader_read_at(r, p, off);
}

inline std::tuple<std::int64_t, Error> bytes_reader_seek(
    ByteReader* r, std::int64_t offset, std::int64_t whence) {
    return strings_reader_seek(r, offset, whence);
}

inline std::int64_t bytes_reader_len(ByteReader* r) {
    return strings_reader_len(r);
}

inline std::int64_t bytes_reader_size(ByteReader* r) {
    return strings_reader_size(r);
}

inline void bytes_reader_reset(ByteReader* r, const Slice<std::uint8_t>& b) {
    strings_reader_reset(r, string_from_bytes(b));
}

inline std::tuple<std::int64_t, Error> bytes_reader_write_to_file(
    ByteReader* r, OsFile* w) {
    return strings_reader_write_to_file(r, w);
}

inline std::tuple<std::int64_t, Error> bytes_reader_write_to_writer(
    ByteReader* r, BufWriter* w) {
    return strings_reader_write_to_writer(r, w);
}

inline std::tuple<std::int64_t, Error> bytes_reader_write_to(
    ByteReader* r, StrBuilder* w) {
    return strings_reader_write_to(r, w);
}
inline std::tuple<std::int64_t, Error> bytes_reader_write_to(
    ByteReader* r, ByteBuffer* w) {
    return strings_reader_write_to(r, w);
}
inline std::tuple<std::int64_t, Error> bytes_reader_write_to(
    ByteReader* r, OsFile* w) {
    return strings_reader_write_to_file(r, w);
}
inline std::tuple<std::int64_t, Error> bytes_reader_write_to(
    ByteReader* r, BufWriter* w) {
    return strings_reader_write_to_writer(r, w);
}
inline std::tuple<std::int64_t, Error> bytes_reader_write_to(
    ByteReader* r, const Any& w) {
    return strings_reader_write_to(r, w);
}

// ---------------------------------------------------------------- bytes.Buffer

// a growable byte buffer. off is the start of the unread region, so Len is the
// unread byte count and reading never copies the whole buffer until it has to.
struct ByteBuffer {
    std::string buf;
    std::int64_t off = 0;
    std::int64_t last_read = 0;
};

// bytes.Buffer has its own UnreadByte sentinel, separate from the bufio one.
inline Error bytes_err_unread_byte() {
    Error e = new_error(std::string("bytes.Buffer: UnreadByte: previous "
                                    "operation was not a successful read"));
    e.ident = -11;
    return e;
}

inline void bytes_buffer_check(const ByteBuffer* b) {
    if (b == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
}

inline void bytes_buffer_compact(ByteBuffer& b) {
    if (b.off > 0) {
        b.buf.erase(0, static_cast<std::size_t>(b.off));
        b.off = 0;
    }
}

inline ByteBuffer* bytes_new_buffer(const Slice<std::uint8_t>& data) {
    ByteBuffer* b = new ByteBuffer();
    b->buf = string_from_bytes(data);
    return b;
}

inline ByteBuffer* bytes_new_buffer_string(const std::string& s) {
    ByteBuffer* b = new ByteBuffer();
    b->buf = s;
    return b;
}

inline std::int64_t bytes_buffer_len(ByteBuffer& b) {
    return static_cast<std::int64_t>(b.buf.size()) - b.off;
}

inline std::int64_t bytes_buffer_cap(ByteBuffer& b) {
    // std::string does not expose go's allocation classes. reporting the
    // current storage is the closest stable answer, and Cap >= Len always
    // holds, which is the property programs actually rely on.
    return static_cast<std::int64_t>(b.buf.size());
}

inline void bytes_buffer_reset(ByteBuffer& b) {
    b.buf.clear();
    b.off = 0;
    b.last_read = 0;
}

inline void bytes_buffer_grow(ByteBuffer& b, std::int64_t n) {
    if (n < 0) {
        panic(std::string("bytes.Buffer.Grow: negative count"));
    }
    const std::int64_t want =
        bytes_buffer_len(b) + n;
    if (want > static_cast<std::int64_t>(b.buf.size())) {
        b.buf.reserve(static_cast<std::size_t>(want));
    }
}

inline void bytes_buffer_truncate(ByteBuffer& b, std::int64_t n) {
    if (n < 0 || n > bytes_buffer_len(b)) {
        panic(std::string("bytes.Buffer: truncation out of range"));
    }
    b.buf.resize(static_cast<std::size_t>(b.off + n));
}

inline std::tuple<std::int64_t, Error> bytes_buffer_write(
    ByteBuffer& b, const Slice<std::uint8_t>& p) {
    b.last_read = 0;
    bytes_buffer_compact(b);
    const std::string text = string_from_bytes(p);
    b.buf += text;
    return std::make_tuple(static_cast<std::int64_t>(text.size()), Error{});
}

inline std::tuple<std::int64_t, Error> bytes_buffer_write_string(
    ByteBuffer& b, const std::string& s) {
    b.last_read = 0;
    bytes_buffer_compact(b);
    b.buf += s;
    return std::make_tuple(static_cast<std::int64_t>(s.size()), Error{});
}

inline Error bytes_buffer_write_byte(ByteBuffer& b, std::uint8_t c) {
    b.last_read = 0;
    bytes_buffer_compact(b);
    b.buf.push_back(static_cast<char>(c));
    return Error{};
}

inline std::tuple<std::int64_t, Error> bytes_buffer_write_rune(
    ByteBuffer& b, std::int32_t r) {
    b.last_read = 0;
    bytes_buffer_compact(b);
    std::string out;
    append_rune(out, r);
    b.buf += out;
    return std::make_tuple(static_cast<std::int64_t>(out.size()), Error{});
}

inline Slice<std::uint8_t> bytes_buffer_bytes(ByteBuffer& b) {
    return bytes_from_string(b.buf.substr(static_cast<std::size_t>(b.off)));
}

inline std::string bytes_buffer_string(ByteBuffer& b) {
    return b.buf.substr(static_cast<std::size_t>(b.off));
}

inline Slice<std::uint8_t> bytes_buffer_next(ByteBuffer& b, std::int64_t n) {
    b.last_read = 0;
    if (n <= 0) {
        return Slice<std::uint8_t>();
    }
    const std::int64_t remain = bytes_buffer_len(b);
    std::int64_t take = n;
    if (take > remain) {
        take = remain;
    }
    const std::string out =
        b.buf.substr(static_cast<std::size_t>(b.off),
                     static_cast<std::size_t>(take));
    b.off += take;
    if (take > 0) {
        b.last_read = -1;
    }
    return bytes_from_string(out);
}

inline std::tuple<std::int64_t, Error> bytes_buffer_read(
    ByteBuffer& b, const Slice<std::uint8_t>& p) {
    b.last_read = 0;
    if (bytes_buffer_len(b) == 0) {
        return std::make_tuple(std::int64_t(0), io_eof());
    }
    const std::int64_t remain = bytes_buffer_len(b);
    std::int64_t n = static_cast<std::int64_t>(p.len);
    if (n > remain) {
        n = remain;
    }
    std::int64_t k = 0;
    while (k < n) {
        p[static_cast<std::size_t>(k)] = static_cast<std::uint8_t>(
            b.buf[static_cast<std::size_t>(b.off + k)]);
        k += 1;
    }
    b.off += n;
    if (n > 0) {
        b.last_read = -1;
    }
    return std::make_tuple(n, Error{});
}

inline std::tuple<std::uint8_t, Error> bytes_buffer_read_byte(ByteBuffer& b) {
    b.last_read = 0;
    if (bytes_buffer_len(b) == 0) {
        return std::make_tuple(std::uint8_t(0), io_eof());
    }
    const std::uint8_t c =
        static_cast<std::uint8_t>(b.buf[static_cast<std::size_t>(b.off)]);
    b.off += 1;
    b.last_read = -1;
    return std::make_tuple(c, Error{});
}

inline std::tuple<std::int32_t, std::int64_t, Error> bytes_buffer_read_rune(
    ByteBuffer& b) {
    b.last_read = 0;
    if (bytes_buffer_len(b) == 0) {
        return std::make_tuple(std::int32_t(0), std::int64_t(0), io_eof());
    }
    std::int64_t cp = 0;
    std::size_t w = decode_rune(b.buf, static_cast<std::size_t>(b.off), cp);
    if (w == 0) {
        cp = 0xfffd;
        w = 1;
    }
    b.off += static_cast<std::int64_t>(w);
    b.last_read = static_cast<std::int64_t>(w);
    return std::make_tuple(static_cast<std::int32_t>(cp),
                           static_cast<std::int64_t>(w), Error{});
}

inline Error bytes_buffer_unread_byte(ByteBuffer& b) {
    // go allows unreading after any read operation, not just ReadByte.
    if (b.last_read == 0) {
        return bytes_err_unread_byte();
    }
    b.last_read = 0;
    if (b.off > 0) {
        b.off -= 1;
    }
    return Error{};
}

inline Error bytes_buffer_unread_rune(ByteBuffer& b) {
    // only ReadRune leaves a positive width; other reads use -1.
    if (b.last_read <= 0) {
        return new_error(std::string("bytes.Buffer: UnreadRune: previous "
                                     "operation was not a successful "
                                     "ReadRune"));
    }
    if (b.off >= b.last_read) {
        b.off -= b.last_read;
    }
    b.last_read = 0;
    return Error{};
}

inline std::tuple<std::string, Error> bytes_buffer_read_string(
    ByteBuffer& b, std::uint8_t delim) {
    b.last_read = 0;
    const std::string rest = b.buf.substr(static_cast<std::size_t>(b.off));
    const std::size_t at = rest.find(static_cast<char>(delim));
    if (at == std::string::npos) {
        b.off = static_cast<std::int64_t>(b.buf.size());
        b.last_read = -1;
        return std::make_tuple(rest, io_eof());
    }
    const std::string out = rest.substr(0, at + 1);
    b.off += static_cast<std::int64_t>(out.size());
    b.last_read = -1;
    return std::make_tuple(out, Error{});
}

inline std::tuple<Slice<std::uint8_t>, Error> bytes_buffer_read_bytes(
    ByteBuffer& b, std::uint8_t delim) {
    auto [text, err] = bytes_buffer_read_string(b, delim);
    return std::make_tuple(bytes_from_string(text), err);
}

inline std::int64_t bytes_buffer_available(ByteBuffer& b) {
    return bytes_buffer_cap(b) - bytes_buffer_len(b);
}

inline std::tuple<std::int64_t, Error> bytes_buffer_write_to_file(
    ByteBuffer& b, OsFile* w) {
    const std::string rest = bytes_buffer_string(b);
    auto [n, err] = os_file_write_string(w, rest);
    if (!err.nil) {
        return std::make_tuple(n, err);
    }
    bytes_buffer_reset(b);
    return std::make_tuple(n, Error{});
}

inline std::tuple<std::int64_t, Error> bytes_buffer_write_to_writer(
    ByteBuffer& b, BufWriter* w) {
    const std::string rest = bytes_buffer_string(b);
    auto [n, err] = bufio_writer_write_string(w, rest);
    if (!err.nil) {
        return std::make_tuple(n, err);
    }
    bytes_buffer_reset(b);
    return std::make_tuple(n, Error{});
}

inline std::tuple<std::int64_t, Error> bytes_buffer_write_to(
    ByteBuffer& b, StrBuilder* w) {
    const std::string rest = bytes_buffer_string(b);
    auto [n, err] = strings_builder_write_string(w, rest);
    if (!err.nil) {
        return std::make_tuple(n, err);
    }
    bytes_buffer_reset(b);
    return std::make_tuple(n, Error{});
}

inline std::tuple<std::int64_t, Error> bytes_buffer_write_to(
    ByteBuffer& b, ByteBuffer* w) {
    const std::string rest = bytes_buffer_string(b);
    auto [n, err] = bytes_buffer_write_string(w, rest);
    if (!err.nil) {
        return std::make_tuple(n, err);
    }
    bytes_buffer_reset(b);
    return std::make_tuple(n, Error{});
}

inline std::tuple<std::int64_t, Error> bytes_buffer_write_to(
    ByteBuffer& b, OsFile* w) {
    return bytes_buffer_write_to_file(b, w);
}

inline std::tuple<std::int64_t, Error> bytes_buffer_write_to(
    ByteBuffer& b, BufWriter* w) {
    return bytes_buffer_write_to_writer(b, w);
}

inline std::tuple<std::int64_t, Error> bytes_buffer_write_to(
    ByteBuffer& b, const Any& w) {
    // try common concrete writer types
    if (w.holds<StrBuilder*>()) {
        return bytes_buffer_write_to(b, any_assert<StrBuilder*>(w));
    }
    if (w.holds<ByteBuffer*>()) {
        return bytes_buffer_write_to(b, any_assert<ByteBuffer*>(w));
    }
    if (w.holds<OsFile*>()) {
        return bytes_buffer_write_to(b, any_assert<OsFile*>(w));
    }
    if (w.holds<BufWriter*>()) {
        return bytes_buffer_write_to(b, any_assert<BufWriter*>(w));
    }
    return std::make_tuple(std::int64_t(0),
                           new_error("bytes.Buffer.WriteTo: unsupported writer type"));
}

// pointer forwarding overloads for the mutable buffer.
inline std::int64_t bytes_buffer_len(ByteBuffer* b) {
    bytes_buffer_check(b);
    return bytes_buffer_len(*b);
}

inline std::int64_t bytes_buffer_cap(ByteBuffer* b) {
    bytes_buffer_check(b);
    return bytes_buffer_cap(*b);
}

inline void bytes_buffer_reset(ByteBuffer* b) {
    bytes_buffer_check(b);
    bytes_buffer_reset(*b);
}

inline void bytes_buffer_grow(ByteBuffer* b, std::int64_t n) {
    bytes_buffer_check(b);
    bytes_buffer_grow(*b, n);
}

inline void bytes_buffer_truncate(ByteBuffer* b, std::int64_t n) {
    bytes_buffer_check(b);
    bytes_buffer_truncate(*b, n);
}

inline std::tuple<std::int64_t, Error> bytes_buffer_write(
    ByteBuffer* b, const Slice<std::uint8_t>& p) {
    bytes_buffer_check(b);
    return bytes_buffer_write(*b, p);
}

inline std::tuple<std::int64_t, Error> bytes_buffer_write_string(
    ByteBuffer* b, const std::string& s) {
    bytes_buffer_check(b);
    return bytes_buffer_write_string(*b, s);
}

inline Error bytes_buffer_write_byte(ByteBuffer* b, std::uint8_t c) {
    bytes_buffer_check(b);
    return bytes_buffer_write_byte(*b, c);
}

inline std::tuple<std::int64_t, Error> bytes_buffer_write_rune(
    ByteBuffer* b, std::int32_t r) {
    bytes_buffer_check(b);
    return bytes_buffer_write_rune(*b, r);
}

inline Slice<std::uint8_t> bytes_buffer_bytes(ByteBuffer* b) {
    bytes_buffer_check(b);
    return bytes_buffer_bytes(*b);
}

inline std::string bytes_buffer_string(ByteBuffer* b) {
    bytes_buffer_check(b);
    return bytes_buffer_string(*b);
}

inline Slice<std::uint8_t> bytes_buffer_next(ByteBuffer* b, std::int64_t n) {
    bytes_buffer_check(b);
    return bytes_buffer_next(*b, n);
}

inline std::tuple<std::int64_t, Error> bytes_buffer_read(
    ByteBuffer* b, const Slice<std::uint8_t>& p) {
    bytes_buffer_check(b);
    return bytes_buffer_read(*b, p);
}

inline std::tuple<std::uint8_t, Error> bytes_buffer_read_byte(ByteBuffer* b) {
    bytes_buffer_check(b);
    return bytes_buffer_read_byte(*b);
}

inline std::tuple<std::int32_t, std::int64_t, Error> bytes_buffer_read_rune(
    ByteBuffer* b) {
    bytes_buffer_check(b);
    return bytes_buffer_read_rune(*b);
}

inline Error bytes_buffer_unread_byte(ByteBuffer* b) {
    bytes_buffer_check(b);
    return bytes_buffer_unread_byte(*b);
}

inline Error bytes_buffer_unread_rune(ByteBuffer* b) {
    bytes_buffer_check(b);
    return bytes_buffer_unread_rune(*b);
}

inline std::tuple<std::string, Error> bytes_buffer_read_string(
    ByteBuffer* b, std::uint8_t delim) {
    bytes_buffer_check(b);
    return bytes_buffer_read_string(*b, delim);
}

inline std::tuple<Slice<std::uint8_t>, Error> bytes_buffer_read_bytes(
    ByteBuffer* b, std::uint8_t delim) {
    bytes_buffer_check(b);
    return bytes_buffer_read_bytes(*b, delim);
}

inline std::int64_t bytes_buffer_available(ByteBuffer* b) {
    bytes_buffer_check(b);
    return bytes_buffer_available(*b);
}

inline std::tuple<std::int64_t, Error> bytes_buffer_write_to_file(
    ByteBuffer* b, OsFile* w) {
    bytes_buffer_check(b);
    return bytes_buffer_write_to_file(*b, w);
}

inline std::tuple<std::int64_t, Error> bytes_buffer_write_to_writer(
    ByteBuffer* b, BufWriter* w) {
    bytes_buffer_check(b);
    return bytes_buffer_write_to_writer(*b, w);
}

inline std::tuple<std::int64_t, Error> bytes_buffer_write_to(
    ByteBuffer* b, StrBuilder* w) {
    bytes_buffer_check(b);
    return bytes_buffer_write_to(*b, w);
}
inline std::tuple<std::int64_t, Error> bytes_buffer_write_to(
    ByteBuffer* b, ByteBuffer* w) {
    bytes_buffer_check(b);
    return bytes_buffer_write_to(*b, w);
}
inline std::tuple<std::int64_t, Error> bytes_buffer_write_to(
    ByteBuffer* b, OsFile* w) {
    bytes_buffer_check(b);
    return bytes_buffer_write_to(*b, w);
}
inline std::tuple<std::int64_t, Error> bytes_buffer_write_to(
    ByteBuffer* b, BufWriter* w) {
    bytes_buffer_check(b);
    return bytes_buffer_write_to(*b, w);
}
inline std::tuple<std::int64_t, Error> bytes_buffer_write_to(
    ByteBuffer* b, const Any& w) {
    bytes_buffer_check(b);
    return bytes_buffer_write_to(*b, w);
}

// ---------------------------------------------------------------- strings.Replacer

struct StrReplacer {
    std::vector<std::pair<std::string, std::string>> pairs;
};

inline void strings_replacer_check(const StrReplacer* r) {
    if (r == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
}

inline StrReplacer* strings_new_replacer(const std::vector<std::string>& args) {
    if (args.size() % 2 != 0) {
        panic(std::string("strings.NewReplacer: odd argument count"));
    }
    StrReplacer* r = new StrReplacer();
    std::size_t i = 0;
    while (i + 1 < args.size()) {
        r->pairs.push_back(std::make_pair(args[i], args[i + 1]));
        i += 2;
    }
    return r;
}

// the first matching old string in argument order wins at every position, and
// matches never overlap, exactly as strings.Replacer documents.
inline std::string strings_replacer_replace(StrReplacer* r,
                                            const std::string& s) {
    strings_replacer_check(r);
    std::string out;
    std::size_t at = 0;
    while (at < s.size()) {
        bool matched = false;
        std::size_t i = 0;
        while (i < r->pairs.size()) {
            const std::string& old_text = r->pairs[i].first;
            if (!old_text.empty() && s.size() - at >= old_text.size()
                && s.compare(at, old_text.size(), old_text) == 0) {
                out += r->pairs[i].second;
                at += old_text.size();
                matched = true;
                break;
            }
            i += 1;
        }
        if (!matched) {
            out.push_back(s[at]);
            at += 1;
        }
    }
    return out;
}

inline std::tuple<std::int64_t, Error> strings_replacer_write_string(
    StrReplacer* r, OsFile* w, const std::string& s) {
    return os_file_write_string(w, strings_replacer_replace(r, s));
}

inline std::tuple<std::int64_t, Error> strings_replacer_write_string(
    StrReplacer* r, BufWriter* w, const std::string& s) {
    return bufio_writer_write_string(w, strings_replacer_replace(r, s));
}

inline std::tuple<std::int64_t, Error> strings_replacer_write_string(
    StrReplacer* r, StrBuilder* w, const std::string& s) {
    return strings_builder_write_string(w, strings_replacer_replace(r, s));
}

inline std::tuple<std::int64_t, Error> strings_replacer_write_string(
    StrReplacer* r, ByteBuffer* w, const std::string& s) {
    return bytes_buffer_write_string(w, strings_replacer_replace(r, s));
}

// ---------------------------------------------------------------- extra strings helpers

inline std::int64_t strings_index_any(const std::string& s,
                                      const std::string& chars) {
    std::size_t at = 0;
    while (at < s.size()) {
        std::int64_t cp = 0;
        std::size_t w = decode_rune(s, at, cp);
        if (w == 0) {
            cp = 0xfffd;
            w = 1;
        }
        if (strings_contains_rune(chars, static_cast<std::int32_t>(cp))) {
            return static_cast<std::int64_t>(at);
        }
        at += w;
    }
    return -1;
}

inline std::int64_t strings_last_index_any(const std::string& s,
                                           const std::string& chars) {
    std::int64_t found = -1;
    std::size_t at = 0;
    while (at < s.size()) {
        std::int64_t cp = 0;
        std::size_t w = decode_rune(s, at, cp);
        if (w == 0) {
            cp = 0xfffd;
            w = 1;
        }
        if (strings_contains_rune(chars, static_cast<std::int32_t>(cp))) {
            found = static_cast<std::int64_t>(at);
        }
        at += w;
    }
    return found;
}

inline std::int64_t strings_last_index_func(
    const std::string& s, const std::function<bool(std::int32_t)>& f) {
    std::int64_t found = -1;
    std::size_t at = 0;
    while (at < s.size()) {
        std::int64_t cp = 0;
        std::size_t w = decode_rune(s, at, cp);
        if (w == 0) {
            cp = 0xfffd;
            w = 1;
        }
        if (f(static_cast<std::int32_t>(cp))) {
            found = static_cast<std::int64_t>(at);
        }
        at += w;
    }
    return found;
}

inline std::string strings_trim_left_func(
    const std::string& s, const std::function<bool(std::int32_t)>& f) {
    std::size_t at = 0;
    while (at < s.size()) {
        std::int64_t cp = 0;
        std::size_t w = decode_rune(s, at, cp);
        if (w == 0) {
            cp = 0xfffd;
            w = 1;
        }
        if (!f(static_cast<std::int32_t>(cp))) {
            break;
        }
        at += w;
    }
    return s.substr(at);
}

inline std::string strings_trim_right_func(
    const std::string& s, const std::function<bool(std::int32_t)>& f) {
    std::size_t end = s.size();
    while (end > 0) {
        // find the start of the last rune without decoding forwards.
        std::size_t start = end - 1;
        while (start > 0
               && (static_cast<unsigned char>(s[start]) & 0xc0) == 0x80) {
            start -= 1;
        }
        std::int64_t cp = 0;
        std::size_t w = decode_rune(s, start, cp);
        if (w == 0 || start + w != end) {
            cp = 0xfffd;
        }
        if (!f(static_cast<std::int32_t>(cp))) {
            break;
        }
        end = start;
    }
    return s.substr(0, end);
}

inline std::string strings_trim_func(
    const std::string& s, const std::function<bool(std::int32_t)>& f) {
    return strings_trim_right_func(strings_trim_left_func(s, f), f);
}

// ToValidUTF8 replaces each run of invalid bytes with the replacement string,
// matching the standard library's rule of one replacement per run.
inline std::string strings_to_valid_utf8(const std::string& s,
                                         const std::string& replacement) {
    std::string out;
    std::size_t at = 0;
    while (at < s.size()) {
        std::int64_t cp = 0;
        std::size_t w = decode_rune(s, at, cp);
        if (w == 0) {
            while (at < s.size() && decode_rune(s, at, cp) == 0) {
                at += 1;
            }
            out += replacement;
            continue;
        }
        out.append(s, at, w);
        at += w;
    }
    return out;
}

inline std::string strings_clone(const std::string& s) {
    return s;
}

// ---------------------------------------------------------------- extra bytes helpers

inline Slice<Slice<std::uint8_t>> bytes_parts_from_strings(
    const Slice<std::string>& parts) {
    auto out = std::make_shared<std::vector<Slice<std::uint8_t>>>();
    std::size_t i = 0;
    while (i < parts.len) {
        out->push_back(bytes_from_string(parts[i]));
        i += 1;
    }
    const std::size_t n = out->size();
    return Slice<Slice<std::uint8_t>>(out, 0, n, n);
}

inline bool bytes_has_prefix(const Slice<std::uint8_t>& s,
                             const Slice<std::uint8_t>& prefix) {
    return strings_has_prefix(string_from_bytes(s), string_from_bytes(prefix));
}

inline bool bytes_has_suffix(const Slice<std::uint8_t>& s,
                             const Slice<std::uint8_t>& suffix) {
    return strings_has_suffix(string_from_bytes(s), string_from_bytes(suffix));
}

inline bool bytes_contains_any(const Slice<std::uint8_t>& s,
                               const std::string& chars) {
    return strings_contains_any(string_from_bytes(s), chars);
}

inline bool bytes_contains_rune(const Slice<std::uint8_t>& s,
                                std::int32_t r) {
    return strings_contains_rune(string_from_bytes(s), r);
}

inline bool bytes_equal_fold(const Slice<std::uint8_t>& a,
                             const Slice<std::uint8_t>& b) {
    return strings_equal_fold(string_from_bytes(a), string_from_bytes(b));
}

inline std::int64_t bytes_index_byte(const Slice<std::uint8_t>& s,
                                     std::uint8_t c) {
    return strings_index_byte(string_from_bytes(s),
                              static_cast<std::int32_t>(c));
}

inline std::int64_t bytes_last_index_byte(const Slice<std::uint8_t>& s,
                                          std::uint8_t c) {
    return strings_last_index_byte(string_from_bytes(s),
                                   static_cast<std::int32_t>(c));
}

inline std::int64_t bytes_index_rune(const Slice<std::uint8_t>& s,
                                     std::int32_t r) {
    return strings_index_rune(string_from_bytes(s), r);
}

inline std::int64_t bytes_index_any(const Slice<std::uint8_t>& s,
                                    const std::string& chars) {
    return strings_index_any(string_from_bytes(s), chars);
}

inline Slice<Slice<std::uint8_t>> bytes_split_n(
    const Slice<std::uint8_t>& s, const Slice<std::uint8_t>& sep,
    std::int64_t n) {
    return bytes_parts_from_strings(
        strings_split_n(string_from_bytes(s), string_from_bytes(sep), n));
}

inline Slice<Slice<std::uint8_t>> bytes_split_after(
    const Slice<std::uint8_t>& s, const Slice<std::uint8_t>& sep) {
    return bytes_parts_from_strings(
        strings_split_after(string_from_bytes(s), string_from_bytes(sep)));
}

inline Slice<Slice<std::uint8_t>> bytes_split_after_n(
    const Slice<std::uint8_t>& s, const Slice<std::uint8_t>& sep,
    std::int64_t n) {
    return bytes_parts_from_strings(
        strings_split_after_n(string_from_bytes(s), string_from_bytes(sep), n));
}

inline Slice<std::uint8_t> bytes_replace(const Slice<std::uint8_t>& s,
                                         const Slice<std::uint8_t>& old_text,
                                         const Slice<std::uint8_t>& new_text,
                                         std::int64_t n) {
    return bytes_from_string(strings_replace(
        string_from_bytes(s), string_from_bytes(old_text),
        string_from_bytes(new_text), n));
}

inline Slice<std::uint8_t> bytes_replace_all(
    const Slice<std::uint8_t>& s, const Slice<std::uint8_t>& old_text,
    const Slice<std::uint8_t>& new_text) {
    return bytes_from_string(strings_replace_all(
        string_from_bytes(s), string_from_bytes(old_text),
        string_from_bytes(new_text)));
}

inline Slice<std::uint8_t> bytes_trim(const Slice<std::uint8_t>& s,
                                      const std::string& cutset) {
    return bytes_from_string(strings_trim(string_from_bytes(s), cutset));
}

inline Slice<std::uint8_t> bytes_trim_left(const Slice<std::uint8_t>& s,
                                           const std::string& cutset) {
    return bytes_from_string(strings_trim_left(string_from_bytes(s), cutset));
}

inline Slice<std::uint8_t> bytes_trim_right(
    const Slice<std::uint8_t>& s, const std::string& cutset) {
    return bytes_from_string(strings_trim_right(string_from_bytes(s), cutset));
}

inline Slice<std::uint8_t> bytes_trim_prefix(
    const Slice<std::uint8_t>& s, const Slice<std::uint8_t>& prefix) {
    return bytes_from_string(
        strings_trim_prefix(string_from_bytes(s), string_from_bytes(prefix)));
}

inline Slice<std::uint8_t> bytes_trim_suffix(
    const Slice<std::uint8_t>& s, const Slice<std::uint8_t>& suffix) {
    return bytes_from_string(
        strings_trim_suffix(string_from_bytes(s), string_from_bytes(suffix)));
}

inline Slice<std::uint8_t> bytes_to_lower(const Slice<std::uint8_t>& s) {
    return bytes_from_string(strings_to_lower(string_from_bytes(s)));
}

inline Slice<std::uint8_t> bytes_to_upper(const Slice<std::uint8_t>& s) {
    return bytes_from_string(strings_to_upper(string_from_bytes(s)));
}

inline Slice<std::uint8_t> bytes_title(const Slice<std::uint8_t>& s) {
    return bytes_from_string(strings_title(string_from_bytes(s)));
}

inline Slice<std::uint8_t> bytes_to_title(const Slice<std::uint8_t>& s) {
    return bytes_from_string(strings_to_title(string_from_bytes(s)));
}

inline Slice<std::uint8_t> bytes_map(
    const std::function<std::int32_t(std::int32_t)>& f,
    const Slice<std::uint8_t>& s) {
    return bytes_from_string(strings_map(f, string_from_bytes(s)));
}

inline Slice<Slice<std::uint8_t>> bytes_fields_func(
    const Slice<std::uint8_t>& s,
    const std::function<bool(std::int32_t)>& f) {
    return bytes_parts_from_strings(
        strings_fields_func(string_from_bytes(s), f));
}

inline std::int64_t bytes_index_func(
    const Slice<std::uint8_t>& s,
    const std::function<bool(std::int32_t)>& f) {
    return strings_index_func(string_from_bytes(s), f);
}

inline bool bytes_contains_func(
    const Slice<std::uint8_t>& s,
    const std::function<bool(std::int32_t)>& f) {
    return strings_contains_func(string_from_bytes(s), f);
}

inline std::int64_t bytes_last_index_func(
    const Slice<std::uint8_t>& s,
    const std::function<bool(std::int32_t)>& f) {
    return strings_last_index_func(string_from_bytes(s), f);
}

inline std::tuple<Slice<std::uint8_t>, Slice<std::uint8_t>, bool> bytes_cut(
    const Slice<std::uint8_t>& s, const Slice<std::uint8_t>& sep) {
    auto [before, after, found] =
        strings_cut(string_from_bytes(s), string_from_bytes(sep));
    return std::make_tuple(bytes_from_string(before),
                           bytes_from_string(after), found);
}

inline std::tuple<Slice<std::uint8_t>, bool> bytes_cut_prefix(
    const Slice<std::uint8_t>& s, const Slice<std::uint8_t>& prefix) {
    auto [rest, found] =
        strings_cut_prefix(string_from_bytes(s), string_from_bytes(prefix));
    return std::make_tuple(bytes_from_string(rest), found);
}

inline std::tuple<Slice<std::uint8_t>, bool> bytes_cut_suffix(
    const Slice<std::uint8_t>& s, const Slice<std::uint8_t>& suffix) {
    auto [rest, found] =
        strings_cut_suffix(string_from_bytes(s), string_from_bytes(suffix));
    return std::make_tuple(bytes_from_string(rest), found);
}

inline Slice<std::int32_t> bytes_runes(const Slice<std::uint8_t>& s) {
    const std::string text = string_from_bytes(s);
    auto out = std::make_shared<std::vector<std::int32_t>>();
    std::size_t at = 0;
    while (at < text.size()) {
        std::int64_t cp = 0;
        std::size_t w = decode_rune(text, at, cp);
        if (w == 0) {
            cp = 0xfffd;
            w = 1;
        }
        out->push_back(static_cast<std::int32_t>(cp));
        at += w;
    }
    const std::size_t n = out->size();
    return Slice<std::int32_t>(out, 0, n, n);
}

// ---------------------------------------------------------------- io over containers

// raw byte reads so io.Copy can treat a reader as a byte stream without
// materialising the whole remaining value each time.
inline std::tuple<std::int64_t, Error> strings_reader_read_raw(
    StrReader* r, void* data, std::size_t len) {
    strings_reader_check(r);
    const std::int64_t remain =
        static_cast<std::int64_t>(r->s.size()) - r->i;
    if (remain <= 0) {
        return std::make_tuple(std::int64_t(0), io_eof());
    }
    std::size_t n = len;
    if (n > static_cast<std::size_t>(remain)) {
        n = static_cast<std::size_t>(remain);
    }
    std::memcpy(data, r->s.data() + r->i, n);
    r->i += static_cast<std::int64_t>(n);
    r->prev = -1;
    return std::make_tuple(static_cast<std::int64_t>(n), Error{});
}

inline std::tuple<std::int64_t, Error> bytes_buffer_read_raw(
    ByteBuffer& b, void* data, std::size_t len) {
    b.last_read = 0;
    const std::int64_t remain = bytes_buffer_len(b);
    if (remain <= 0) {
        return std::make_tuple(std::int64_t(0), io_eof());
    }
    std::size_t n = len;
    if (n > static_cast<std::size_t>(remain)) {
        n = static_cast<std::size_t>(remain);
    }
    std::memcpy(data, b.buf.data() + b.off, n);
    b.off += static_cast<std::int64_t>(n);
    return std::make_tuple(static_cast<std::int64_t>(n), Error{});
}

inline std::tuple<std::int64_t, Error> bytes_buffer_read_raw(
    ByteBuffer* b, void* data, std::size_t len) {
    bytes_buffer_check(b);
    return bytes_buffer_read_raw(*b, data, len);
}

inline std::tuple<std::int64_t, Error> bytes_buffer_write_raw(
    ByteBuffer& b, const void* data, std::size_t len) {
    b.last_read = 0;
    bytes_buffer_compact(b);
    b.buf.append(static_cast<const char*>(data), len);
    return std::make_tuple(static_cast<std::int64_t>(len), Error{});
}

inline std::tuple<std::int64_t, Error> bytes_buffer_write_raw(
    ByteBuffer* b, const void* data, std::size_t len) {
    bytes_buffer_check(b);
    return bytes_buffer_write_raw(*b, data, len);
}

inline std::tuple<std::int64_t, Error> strings_builder_write_raw(
    StrBuilder& b, const void* data, std::size_t len) {
    b.buf.append(static_cast<const char*>(data), len);
    return std::make_tuple(static_cast<std::int64_t>(len), Error{});
}

inline std::tuple<std::int64_t, Error> strings_builder_write_raw(
    StrBuilder* b, const void* data, std::size_t len) {
    strings_builder_check(b);
    return strings_builder_write_raw(*b, data, len);
}

inline std::tuple<Slice<std::uint8_t>, Error> io_read_all(StrReader* r) {
    strings_reader_check(r);
    const std::string rest = r->s.substr(static_cast<std::size_t>(r->i));
    r->i = static_cast<std::int64_t>(r->s.size());
    return std::make_tuple(bytes_from_string(rest), Error{});
}

inline std::tuple<Slice<std::uint8_t>, Error> io_read_all(ByteBuffer* b) {
    bytes_buffer_check(b);
    const std::string rest = bytes_buffer_string(*b);
    bytes_buffer_reset(*b);
    return std::make_tuple(bytes_from_string(rest), Error{});
}

inline std::tuple<std::int64_t, Error> io_copy(OsFile* dst, StrReader* src) {
    return io_copy_loop(
        [src](void* data, std::size_t len) {
            return strings_reader_read_raw(src, data, len);
        },
        [dst](const void* data, std::size_t len) {
            return os_file_write_raw(dst, data, len);
        });
}

inline std::tuple<std::int64_t, Error> io_copy(BufWriter* dst,
                                               StrReader* src) {
    return io_copy_loop(
        [src](void* data, std::size_t len) {
            return strings_reader_read_raw(src, data, len);
        },
        [dst](const void* data, std::size_t len) {
            return bufio_writer_write_raw(dst, data, len);
        });
}

inline std::tuple<std::int64_t, Error> io_copy(OsFile* dst, ByteBuffer* src) {
    return io_copy_loop(
        [src](void* data, std::size_t len) {
            return bytes_buffer_read_raw(*src, data, len);
        },
        [dst](const void* data, std::size_t len) {
            return os_file_write_raw(dst, data, len);
        });
}

inline std::tuple<std::int64_t, Error> io_copy(BufWriter* dst,
                                               ByteBuffer* src) {
    return io_copy_loop(
        [src](void* data, std::size_t len) {
            return bytes_buffer_read_raw(*src, data, len);
        },
        [dst](const void* data, std::size_t len) {
            return bufio_writer_write_raw(dst, data, len);
        });
}

inline std::tuple<std::int64_t, Error> io_copy(ByteBuffer* dst,
                                               OsFile* src) {
    return io_copy_loop(
        [src](void* data, std::size_t len) {
            return os_file_read_raw(src, data, len);
        },
        [dst](const void* data, std::size_t len) {
            return bytes_buffer_write_raw(*dst, data, len);
        });
}

inline std::tuple<std::int64_t, Error> io_copy(ByteBuffer* dst,
                                               StrReader* src) {
    return io_copy_loop(
        [src](void* data, std::size_t len) {
            return strings_reader_read_raw(src, data, len);
        },
        [dst](const void* data, std::size_t len) {
            return bytes_buffer_write_raw(*dst, data, len);
        });
}

inline std::tuple<std::int64_t, Error> io_copy(ByteBuffer* dst,
                                               BufReader* src) {
    return io_copy_loop(
        [src](void* data, std::size_t len) {
            return bufio_reader_read_raw(src, data, len);
        },
        [dst](const void* data, std::size_t len) {
            return bytes_buffer_write_raw(*dst, data, len);
        });
}

inline std::tuple<std::int64_t, Error> io_copy(StrBuilder* dst, OsFile* src) {
    return io_copy_loop(
        [src](void* data, std::size_t len) {
            return os_file_read_raw(src, data, len);
        },
        [dst](const void* data, std::size_t len) {
            return strings_builder_write_raw(*dst, data, len);
        });
}

inline std::tuple<std::int64_t, Error> io_copy(StrBuilder* dst,
                                               StrReader* src) {
    return io_copy_loop(
        [src](void* data, std::size_t len) {
            return strings_reader_read_raw(src, data, len);
        },
        [dst](const void* data, std::size_t len) {
            return strings_builder_write_raw(*dst, data, len);
        });
}

inline std::tuple<std::int64_t, Error> io_write_string(StrBuilder* b,
                                                       const std::string& s) {
    strings_builder_check(b);
    b->buf += s;
    return std::make_tuple(static_cast<std::int64_t>(s.size()), Error{});
}

inline std::tuple<std::int64_t, Error> io_write_string(ByteBuffer* b,
                                                       const std::string& s) {
    bytes_buffer_check(b);
    return bytes_buffer_write_string(*b, s);
}

// fmt.Fprint and friends also accept the in-memory writers, matching the go
// io.Writer implementations of Builder and Buffer.
template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprint(StrBuilder* b,
                                                   const Args&... args) {
    return strings_builder_write_string(b, sprint(args...));
}

template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprintln(StrBuilder* b,
                                                    const Args&... args) {
    return strings_builder_write_string(b, sprintln(args...));
}

template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprintf(StrBuilder* b,
                                                   const std::string& fmt,
                                                   const Args&... args) {
    return strings_builder_write_string(b, sprintf(fmt, args...));
}

template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprint(ByteBuffer* b,
                                                  const Args&... args) {
    return bytes_buffer_write_string(b, sprint(args...));
}

template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprintln(ByteBuffer* b,
                                                    const Args&... args) {
    return bytes_buffer_write_string(b, sprintln(args...));
}

template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprintf(ByteBuffer* b,
                                                   const std::string& fmt,
                                                   const Args&... args) {
    return bytes_buffer_write_string(b, sprintf(fmt, args...));
}

// ---------------------------------------------------------------- io extras

// one raw read helper per concrete source. the generic io helpers below pick
// the right overload from the static type of their argument, just as the
// existing io.Copy overloads do.
inline std::tuple<std::int64_t, Error> io_read_raw(OsFile* f, void* data,
                                                   std::size_t len) {
    return os_file_read_raw(f, data, len);
}

inline std::tuple<std::int64_t, Error> io_read_raw(BufReader* r, void* data,
                                                   std::size_t len) {
    return bufio_reader_read_raw(r, data, len);
}

inline std::tuple<std::int64_t, Error> io_read_raw(StrReader* r, void* data,
                                                   std::size_t len) {
    return strings_reader_read_raw(r, data, len);
}

inline std::tuple<std::int64_t, Error> io_read_raw(ByteBuffer* b, void* data,
                                                   std::size_t len) {
    return bytes_buffer_read_raw(b, data, len);
}

// one raw write helper per concrete sink.
inline std::tuple<std::int64_t, Error> io_write_raw(OsFile* f,
                                                    const void* data,
                                                    std::size_t len) {
    return os_file_write_raw(f, data, len);
}

inline std::tuple<std::int64_t, Error> io_write_raw(BufWriter* w,
                                                    const void* data,
                                                    std::size_t len) {
    return bufio_writer_write_raw(w, data, len);
}

inline std::tuple<std::int64_t, Error> io_write_raw(StrBuilder* b,
                                                    const void* data,
                                                    std::size_t len) {
    return strings_builder_write_raw(b, data, len);
}

inline std::tuple<std::int64_t, Error> io_write_raw(ByteBuffer* b,
                                                    const void* data,
                                                    std::size_t len) {
    return bytes_buffer_write_raw(b, data, len);
}

// io.CopyN copies exactly n bytes unless the source ends first. reaching the
// limit exactly reports success; a short copy reports io.EOF, matching go.
template <typename Dst, typename Src>
inline std::tuple<std::int64_t, Error> io_copy_n(Dst* dst, Src* src,
                                                 std::int64_t n) {
    std::int64_t total = 0;
    std::uint8_t chunk[65536];
    while (total < n) {
        std::size_t want = sizeof(chunk);
        if (n - total < static_cast<std::int64_t>(want)) {
            want = static_cast<std::size_t>(n - total);
        }
        auto [r, rerr] = io_read_raw(src, chunk, want);
        if (r < 0 || static_cast<std::uint64_t>(r) > want) {
            if (rerr.nil) {
                rerr = new_error("invalid read result");
            }
            return std::make_tuple(total, rerr);
        }
        if (r > 0) {
            auto [w, werr] = io_write_raw(dst, chunk,
                                          static_cast<std::size_t>(r));
            if (w < 0 || w > r) {
                if (werr.nil) {
                    werr = new_error("io: short write");
                }
                return std::make_tuple(total, werr);
            }
            total += w;
            if (!werr.nil) {
                return std::make_tuple(total, werr);
            }
            if (w != r) {
                return std::make_tuple(total, new_error("io: short write"));
            }
        }
        if (!rerr.nil) {
            if (rerr.ident == -1) {
                break;
            }
            return std::make_tuple(total, rerr);
        }
        if (r == 0) {
            break;
        }
    }
    if (total == n) {
        return std::make_tuple(n, Error{});
    }
    return std::make_tuple(total, io_eof());
}

// io.ReadAtLeast fills buf until it has min bytes. a buffer smaller than min
// reports io.ErrShortBuffer before touching the source. a source that ends
// after a partial read reports io.ErrUnexpectedEOF.
template <typename Src>
inline std::tuple<std::int64_t, Error> io_read_at_least(
    Src* src, Slice<std::uint8_t> buf, std::int64_t min) {
    if (static_cast<std::int64_t>(buf.len) < min) {
        return std::make_tuple(std::int64_t(0), io_err_short_buffer());
    }
    std::int64_t n = 0;
    Error err;
    while (n < min && err.nil) {
        const std::size_t want = buf.len - static_cast<std::size_t>(n);
        auto [r, rerr] = io_read_raw(
            src, buf.buf->data() + buf.off + static_cast<std::size_t>(n),
            want);
        if (r < 0 || static_cast<std::uint64_t>(r) > want) {
            err = rerr.nil ? new_error("invalid read result") : rerr;
            break;
        }
        n += r;
        err = rerr;
    }
    if (n >= min) {
        err = Error{};
    } else if (n > 0 && err.ident == -1) {
        err = io_err_unexpected_eof();
    }
    return std::make_tuple(n, err);
}

// io.ReadFull is io.ReadAtLeast against the whole buffer.
template <typename Src>
inline std::tuple<std::int64_t, Error> io_read_full(
    Src* src, Slice<std::uint8_t> buf) {
    return io_read_at_least(src, buf, static_cast<std::int64_t>(buf.len));
}

} // namespace gocpp

#endif // GOCPP_CONTAINERS_HPP
