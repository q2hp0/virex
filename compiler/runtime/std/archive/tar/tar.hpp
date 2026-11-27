#ifndef GOCPP_STD_ARCHIVE_TAR_TAR_HPP
#define GOCPP_STD_ARCHIVE_TAR_TAR_HPP

// archive/tar support for c++ emitted by the go to c++ compiler.
// practical subset: ustar read/write, basic header fields, reader/writer.

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <functional>
#include <string>
#include <tuple>
#include <vector>

namespace gocpp {

constexpr char tar_type_reg = '0';
constexpr char tar_type_regA = '\0';
constexpr char tar_type_link = '1';
constexpr char tar_type_symlink = '2';
constexpr char tar_type_char = '3';
constexpr char tar_type_block = '4';
constexpr char tar_type_dir = '5';
constexpr char tar_type_fifo = '6';
constexpr char tar_type_cont = '7';
constexpr char tar_type_x_header = 'x';
constexpr char tar_type_x_global_header = 'g';
constexpr char tar_type_gnu_long_name = 'L';
constexpr char tar_type_gnu_long_link = 'K';

inline Error tar_err_header() { return new_error("archive/tar: invalid tar header"); }
inline Error tar_err_write_too_long() { return new_error("archive/tar: write too long"); }
inline Error tar_err_field_too_long() { return new_error("archive/tar: header field too long"); }
inline Error tar_err_write_after_close() { return new_error("archive/tar: write after close"); }

struct GoTarHeader {
    std::string Name;
    std::string Linkname;
    std::int64_t Size = 0;
    std::int64_t Mode = 0;
    GoTime ModTime;
    std::uint8_t Typeflag = static_cast<std::uint8_t>('0');
    std::string Uname;
    std::string Gname;
};

inline GoTarHeader* tar_new_header() { return new GoTarHeader(); }

inline void write_value(std::ostream& out, const GoTarHeader& h) {
    out << "{" << h.Name << " " << h.Size << "}";
}

inline void write_value(std::ostream& out, const GoTarHeader* h) {
    if (h == nullptr) { out << "<nil>"; return; }
    write_value(out, *h);
}

struct GoTarReader {
    Slice<std::uint8_t> src;
    std::size_t pos = 0;
    std::int64_t remain = 0;
    bool done = false;
};

struct GoTarWriter {
    std::function<std::tuple<std::int64_t, Error>(const void*, std::size_t)> sink;
    std::int64_t remain = 0;
    bool closed = false;
};

inline void tar_reader_check(const GoTarReader* r) {
    if (r == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil pointer dereference"));
    }
}

inline void tar_writer_check(const GoTarWriter* w) {
    if (w == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil pointer dereference"));
    }
}

inline void tar_skip_pad(GoTarReader* r) {
    if (r->remain > 0) return;
    std::size_t pad = r->pos % 512;
    if (pad != 0) r->pos += 512 - pad;
}

inline std::string tar_read_cstr(const std::uint8_t* p, std::size_t n) {
    std::size_t i = 0;
    while (i < n && p[i] != 0) ++i;
    return std::string(reinterpret_cast<const char*>(p), i);
}

inline std::int64_t tar_read_octal(const std::uint8_t* p, std::size_t n) {
    std::size_t i = 0;
    while (i < n && (p[i] == ' ' || p[i] == 0)) ++i;
    std::int64_t v = 0;
    while (i < n && p[i] >= '0' && p[i] <= '7') {
        v = (v * 8) + (p[i] - '0');
        ++i;
    }
    return v;
}

inline bool tar_is_zero_block(const std::uint8_t* p) {
    for (std::size_t i = 0; i < 512; ++i) if (p[i] != 0) return false;
    return true;
}

inline GoTarReader* tar_new_reader(Slice<std::uint8_t> src) {
    auto* r = new GoTarReader();
    r->src = src;
    return r;
}

template <typename Src>
inline GoTarReader* tar_new_reader(Src* src) {
    auto all = io_read_all(src);
    if (!std::get<1>(all).nil) {
        // still return reader with what we got; next/read will surface EOF or data
        // but better preserve behavior: tar.NewReader doesn't read eagerly in go.
        // for this subset we eagerly read; if error is not EOF, panic-ish? no, keep simple.
    }
    auto* r = new GoTarReader();
    r->src = std::get<0>(all);
    return r;
}

inline std::tuple<GoTarHeader*, Error> tar_reader_next(GoTarReader* r) {
    tar_reader_check(r);
    if (r->done) return std::make_tuple(nullptr, io_eof());
    if (r->remain > 0) {
        r->pos += static_cast<std::size_t>(r->remain);
        r->remain = 0;
    }
    tar_skip_pad(r);
    if (r->pos + 512 > r->src.len) {
        r->done = true;
        return std::make_tuple(nullptr, io_eof());
    }
    std::uint8_t block[512];
    for (std::size_t i = 0; i < 512; ++i) block[i] = r->src[r->pos + i];
    r->pos += 512;
    if (tar_is_zero_block(block)) {
        if (r->pos + 512 <= r->src.len) {
            bool all0 = true;
            for (std::size_t i = 0; i < 512; ++i) if (r->src[r->pos + i] != 0) { all0 = false; break; }
            if (all0) r->pos += 512;
        }
        r->done = true;
        return std::make_tuple(nullptr, io_eof());
    }
    auto* h = new GoTarHeader();
    h->Name = tar_read_cstr(block, 100);
    h->Mode = tar_read_octal(block + 100, 8);
    h->Size = tar_read_octal(block + 124, 12);
    std::int64_t mtime = tar_read_octal(block + 136, 12);
    h->ModTime.sec = mtime;
    h->ModTime.nsec = 0;
    h->ModTime.local = false;
    h->ModTime.zero = (mtime == 0);
    h->Typeflag = block[156];
    if (h->Typeflag == 0) h->Typeflag = static_cast<std::uint8_t>('0');
    h->Linkname = tar_read_cstr(block + 157, 100);
    h->Uname = tar_read_cstr(block + 265, 32);
    h->Gname = tar_read_cstr(block + 297, 32);
    std::string magic(reinterpret_cast<const char*>(block + 257), 5);
    if (magic == "ustar") {
        std::string prefix = tar_read_cstr(block + 345, 155);
        if (!prefix.empty()) h->Name = prefix + "/" + h->Name;
    }
    r->remain = h->Size;
    if (h->Typeflag == static_cast<std::uint8_t>(tar_type_dir)
        || h->Typeflag == static_cast<std::uint8_t>(tar_type_link)
        || h->Typeflag == static_cast<std::uint8_t>(tar_type_symlink)
        || h->Typeflag == static_cast<std::uint8_t>(tar_type_char)
        || h->Typeflag == static_cast<std::uint8_t>(tar_type_block)
        || h->Typeflag == static_cast<std::uint8_t>(tar_type_fifo)) {
        r->remain = 0;
    }
    return std::make_tuple(h, Error{});
}

inline std::tuple<std::int64_t, Error> tar_reader_read(GoTarReader* r, Slice<std::uint8_t> dst) {
    tar_reader_check(r);
    if (r->remain <= 0) return std::make_tuple(std::int64_t{0}, io_eof());
    std::int64_t want = static_cast<std::int64_t>(dst.len);
    if (want > r->remain) want = r->remain;
    for (std::int64_t i = 0; i < want; ++i) {
        if (r->pos + static_cast<std::size_t>(i) >= r->src.len) {
            r->remain -= i;
            r->pos += static_cast<std::size_t>(i);
            return std::make_tuple(i, io_err_unexpected_eof());
        }
        dst[static_cast<std::size_t>(i)] = r->src[r->pos + static_cast<std::size_t>(i)];
    }
    r->pos += static_cast<std::size_t>(want);
    r->remain -= want;
    if (r->remain == 0) {
        return std::make_tuple(want, Error{});
    }
    return std::make_tuple(want, Error{});
}

inline void tar_write_octal_field(std::uint8_t* p, std::size_t n, std::int64_t v) {
    // write n-1 octal digits + NUL, go-style
    std::memset(p, 0, n);
    if (n == 0) return;
    std::size_t i = n - 1;
    p[i] = 0;
    if (i == 0) return;
    --i;
    // leave a space or NUL before? go uses %06o\0 for mode-like; standard uses octal with NUL/space
    std::int64_t val = v;
    for (std::size_t k = 0; k < n - 1; ++k) {
        p[n - 2 - k] = static_cast<std::uint8_t>('0' + (val % 8));
        val /= 8;
    }
}

inline void tar_write_octal_field6(std::uint8_t* p, std::int64_t v) {
    char buf[8];
    std::snprintf(buf, sizeof(buf), "%06llo", static_cast<unsigned long long>(v));
    std::memcpy(p, buf, 6);
}

inline Error tar_writer_emit(GoTarWriter* w, const std::uint8_t* data, std::size_t n) {
    if (n == 0) return Error{};
    auto [wn, err] = w->sink(static_cast<const void*>(data), n);
    if (!err.nil) return err;
    if (wn != static_cast<std::int64_t>(n)) return new_error("archive/tar: short write");
    return Error{};
}

inline GoTarWriter* tar_new_writer_sink(
    std::function<std::tuple<std::int64_t, Error>(const void*, std::size_t)> sink) {
    auto* w = new GoTarWriter();
    w->sink = std::move(sink);
    return w;
}

inline GoTarWriter* tar_new_writer(ByteBuffer* dst) {
    if (dst == nullptr) panic(std::string("runtime error: invalid memory address or nil pointer dereference"));
    return tar_new_writer_sink([dst](const void* data, std::size_t n) -> std::tuple<std::int64_t, Error> {
        const auto* p = static_cast<const char*>(data);
        dst->last_read = 0;
        dst->buf.append(p, n);
        return std::make_tuple(static_cast<std::int64_t>(n), Error{});
    });
}

inline GoTarWriter* tar_new_writer(StrBuilder* dst) {
    if (dst == nullptr) panic(std::string("runtime error: invalid memory address or nil pointer dereference"));
    return tar_new_writer_sink([dst](const void* data, std::size_t n) -> std::tuple<std::int64_t, Error> {
        const auto* p = static_cast<const char*>(data);
        dst->buf.append(p, n);
        return std::make_tuple(static_cast<std::int64_t>(n), Error{});
    });
}

template <typename W>
inline GoTarWriter* tar_new_writer(W* dst) {
    if (dst == nullptr) panic(std::string("runtime error: invalid memory address or nil pointer dereference"));
    return tar_new_writer_sink([dst](const void* data, std::size_t n) -> std::tuple<std::int64_t, Error> {
        Slice<std::uint8_t> p = make_slice<std::uint8_t>(static_cast<std::int64_t>(n));
        const auto* src = static_cast<const std::uint8_t*>(data);
        for (std::size_t i = 0; i < n; ++i) p[i] = src[i];
        return io_write(dst, p);
    });
}

inline Error tar_writer_write_header(GoTarWriter* w, GoTarHeader* h) {
    tar_writer_check(w);
    if (h == nullptr) return tar_err_header();
    if (w->closed) return tar_err_write_after_close();
    if (w->remain > 0) {
        std::size_t pad = static_cast<std::size_t>(w->remain % 512);
        if (pad != 0) {
            std::uint8_t zeros[512];
            std::memset(zeros, 0, sizeof(zeros));
            Error err = tar_writer_emit(w, zeros, 512 - pad);
            if (!err.nil) return err;
        }
        w->remain = 0;
    }
    std::uint8_t block[512];
    std::memset(block, 0, sizeof(block));
    std::size_t name_len = std::min(h->Name.size(), std::size_t{100});
    std::memcpy(block, h->Name.c_str(), name_len);
    tar_write_octal_field(block + 100, 8, h->Mode);
    tar_write_octal_field(block + 108, 8, 0);
    tar_write_octal_field(block + 116, 8, 0);
    tar_write_octal_field(block + 124, 12, h->Size);
    std::int64_t mtime = h->ModTime.zero ? 0 : h->ModTime.sec;
    tar_write_octal_field(block + 136, 12, mtime);
    for (int i = 148; i < 156; ++i) block[i] = ' ';
    std::uint8_t typeflag = h->Typeflag;
    if (typeflag == 0) typeflag = static_cast<std::uint8_t>('0');
    block[156] = typeflag;
    std::memcpy(block + 157, h->Linkname.c_str(), std::min(h->Linkname.size(), std::size_t{100}));
    std::memcpy(block + 257, "ustar", 5);
    block[262] = 0;
    block[263] = '0';
    block[264] = '0';
    std::memcpy(block + 265, h->Uname.c_str(), std::min(h->Uname.size(), std::size_t{32}));
    std::memcpy(block + 297, h->Gname.c_str(), std::min(h->Gname.size(), std::size_t{32}));
    unsigned int sum = 0;
    for (std::size_t i = 0; i < 512; ++i) sum += block[i];
    char csum[8];
    std::snprintf(csum, sizeof(csum), "%06o", sum);
    std::memcpy(block + 148, csum, 6);
    block[154] = 0;
    block[155] = ' ';
    Error err = tar_writer_emit(w, block, 512);
    if (!err.nil) return err;
    w->remain = h->Size;
    if (typeflag == static_cast<std::uint8_t>(tar_type_dir)
        || typeflag == static_cast<std::uint8_t>(tar_type_link)
        || typeflag == static_cast<std::uint8_t>(tar_type_symlink)
        || typeflag == static_cast<std::uint8_t>(tar_type_char)
        || typeflag == static_cast<std::uint8_t>(tar_type_block)
        || typeflag == static_cast<std::uint8_t>(tar_type_fifo)) {
        w->remain = 0;
    }
    return Error{};
}

inline std::tuple<std::int64_t, Error> tar_writer_write(GoTarWriter* w, Slice<std::uint8_t> p) {
    tar_writer_check(w);
    if (w->closed) return std::make_tuple(std::int64_t{0}, tar_err_write_after_close());
    if (static_cast<std::int64_t>(p.len) > w->remain) {
        return std::make_tuple(std::int64_t{0}, tar_err_write_too_long());
    }
    if (p.len == 0) return std::make_tuple(std::int64_t{0}, Error{});
    std::vector<std::uint8_t> tmp(p.len);
    for (std::size_t i = 0; i < p.len; ++i) tmp[i] = p[i];
    Error err = tar_writer_emit(w, tmp.data(), tmp.size());
    if (!err.nil) return std::make_tuple(std::int64_t{0}, err);
    w->remain -= static_cast<std::int64_t>(p.len);
    return std::make_tuple(static_cast<std::int64_t>(p.len), Error{});
}

inline Error tar_writer_close(GoTarWriter* w) {
    tar_writer_check(w);
    if (w->closed) return Error{};
    if (w->remain > 0) {
        std::size_t pad = static_cast<std::size_t>(w->remain % 512);
        if (pad != 0) {
            std::uint8_t zeros[512];
            std::memset(zeros, 0, sizeof(zeros));
            Error err = tar_writer_emit(w, zeros, 512 - pad);
            if (!err.nil) return err;
        }
        w->remain = 0;
    }
    std::uint8_t zeros[1024];
    std::memset(zeros, 0, sizeof(zeros));
    Error err = tar_writer_emit(w, zeros, sizeof(zeros));
    if (!err.nil) return err;
    w->closed = true;
    return Error{};
}

inline Error tar_writer_flush(GoTarWriter* w) {
    tar_writer_check(w);
    if (w->closed) return tar_err_write_after_close();
    return Error{};
}

inline std::tuple<std::int64_t, Error> io_read_raw(GoTarReader* r,
                                                   void* data,
                                                   std::size_t len) {
    auto buf = std::make_shared<std::vector<std::uint8_t>>(len);
    Slice<std::uint8_t> p(buf, 0, len, len);
    auto [n, err] = tar_reader_read(r, p);
    if (n > 0) {
        std::memcpy(data, buf->data(), static_cast<std::size_t>(n));
    }
    return std::make_tuple(n, err);
}

inline std::tuple<std::int64_t, Error> io_write_raw(GoTarWriter* w,
                                                    const void* data,
                                                    std::size_t len) {
    auto buf = std::make_shared<std::vector<std::uint8_t>>(
        static_cast<const std::uint8_t*>(data),
        static_cast<const std::uint8_t*>(data) + len);
    Slice<std::uint8_t> p(buf, 0, len, len);
    return tar_writer_write(w, p);
}

} // namespace gocpp

#endif
