#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <tuple>
#include <vector>

namespace gocpp {

inline bool qp_is_discard_whitespace(unsigned char r) {
    return r == '\n' || r == '\r' || r == ' ' || r == '\t';
}

inline bool qp_has_suffix(const std::vector<std::uint8_t>& v, const char* suf, std::size_t n) {
    if (v.size() < n) return false;
    return std::memcmp(v.data() + (v.size() - n), suf, n) == 0;
}

inline bool qp_has_prefix_bytes(const std::vector<std::uint8_t>& v, const char* pre, std::size_t n) {
    if (v.size() < n) return false;
    return std::memcmp(v.data(), pre, n) == 0;
}

inline void qp_trim_right_discard(std::vector<std::uint8_t>& v) {
    while (!v.empty() && qp_is_discard_whitespace(v.back())) v.pop_back();
}

inline std::tuple<std::uint8_t, Error> qp_read_hex_byte(const std::vector<std::uint8_t>& v, std::size_t off) {
    if (v.size() < off + 2) return std::make_tuple(std::uint8_t(0), io_eof());
    auto from_hex = [](std::uint8_t b) -> std::tuple<std::uint8_t, Error> {
        if (b >= '0' && b <= '9') return std::make_tuple((std::uint8_t)(b - '0'), Error{});
        if (b >= 'A' && b <= 'F') return std::make_tuple((std::uint8_t)(b - 'A' + 10), Error{});
        if (b >= 'a' && b <= 'f') return std::make_tuple((std::uint8_t)(b - 'a' + 10), Error{});
        return std::make_tuple(std::uint8_t(0), new_error("quotedprintable: invalid hex byte"));
    };
    auto [hb, err1] = from_hex(v[off]);
    if (!err1.nil) return std::make_tuple(std::uint8_t(0), err1);
    auto [lb, err2] = from_hex(v[off + 1]);
    if (!err2.nil) return std::make_tuple(std::uint8_t(0), err2);
    return std::make_tuple((std::uint8_t)((hb << 4) | lb), Error{});
}

inline std::string qp_quote_bytes(const std::vector<std::uint8_t>& v) {
    std::string out = "\"";
    for (auto c : v) {
        if (c == '\\') out += "\\\\";
        else if (c == '"') out += "\\\"";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else if (c == '\t') out += "\\t";
        else if (c >= 0x20 && c <= 0x7e) out.push_back((char)c);
        else {
            const char* hex = "0123456789abcdef";
            out += "\\x";
            out.push_back(hex[(c >> 4) & 0xf]);
            out.push_back(hex[c & 0xf]);
        }
    }
    out += "\"";
    return out;
}

struct QPReader {
    IoReadFn src = nullptr;
    Error rerr{};
    std::vector<std::uint8_t> line;
    std::size_t linepos = 0;
    std::vector<std::uint8_t> inbuf;
    std::size_t inpos = 0;
    bool srcEOF = false;
};

inline bool qp_fill(QPReader* r) {
    if (r == nullptr || r->srcEOF) return false;
    if (r->inpos > 0 && r->inpos == r->inbuf.size()) {
        r->inbuf.clear();
        r->inpos = 0;
    } else if (r->inpos > 4096) {
        r->inbuf.erase(r->inbuf.begin(), r->inbuf.begin() + (std::ptrdiff_t)r->inpos);
        r->inpos = 0;
    }
    std::size_t old = r->inbuf.size();
    r->inbuf.resize(old + 4096);
    auto [n, err] = r->src(r->inbuf.data() + old, 4096);
    if (n < 0) n = 0;
    r->inbuf.resize(old + (std::size_t)n);
    if (n == 0) {
        r->srcEOF = true;
        if (!err.nil && !errors_is(err, io_eof())) r->rerr = err;
        else r->rerr = io_eof();
        return false;
    }
    return true;
}

inline bool qp_read_slice_line(QPReader* r, std::vector<std::uint8_t>& out) {
    out.clear();
    for (;;) {
        std::size_t i = r->inpos;
        while (i < r->inbuf.size() && r->inbuf[i] != '\n') ++i;
        if (i < r->inbuf.size()) {
            out.insert(out.end(), r->inbuf.begin() + (std::ptrdiff_t)r->inpos,
                       r->inbuf.begin() + (std::ptrdiff_t)i + 1);
            r->inpos = i + 1;
            return true;
        }
        if (r->srcEOF) {
            if (r->inpos < r->inbuf.size()) {
                out.insert(out.end(), r->inbuf.begin() + (std::ptrdiff_t)r->inpos,
                           r->inbuf.end());
                r->inpos = r->inbuf.size();
                return true;
            }
            return false;
        }
        qp_fill(r);
    }
}

template <typename R>
inline QPReader* quotedprintable_new_reader(R* src) {
    QPReader* r = new QPReader();
    r->src = io_reader_fn(src);
    return r;
}

inline std::tuple<std::int64_t, Error> quotedprintable_reader_read_raw(QPReader* r, void* data, std::size_t n) {
    if (r == nullptr) return std::make_tuple(std::int64_t(0), new_error("quotedprintable: reader is nil"));
    auto* dst = static_cast<std::uint8_t*>(data);
    std::size_t total = 0;
    while (total < n) {
        if (r->linepos >= r->line.size()) {
            r->line.clear();
            r->linepos = 0;
            if (!r->rerr.nil) {
                if (total > 0) return std::make_tuple((std::int64_t)total, Error{});
                Error e = r->rerr;
                r->rerr = Error{};
                return std::make_tuple(std::int64_t(0), e);
            }
            std::vector<std::uint8_t> wholeLine;
            bool got = qp_read_slice_line(r, wholeLine);
            if (!got) {
                if (!r->rerr.nil) {
                    if (total > 0) return std::make_tuple((std::int64_t)total, Error{});
                    Error e = r->rerr; r->rerr = Error{};
                    return std::make_tuple(std::int64_t(0), e);
                }
                if (total > 0) return std::make_tuple((std::int64_t)total, Error{});
                return std::make_tuple(std::int64_t(0), io_eof());
            }
            bool hasLF = qp_has_suffix(wholeLine, "\n", 1);
            bool hasCR = qp_has_suffix(wholeLine, "\r\n", 2);
            std::vector<std::uint8_t> line = wholeLine;
            qp_trim_right_discard(line);
            std::vector<std::uint8_t> rightStripped(wholeLine.begin() + (std::ptrdiff_t)line.size(), wholeLine.end());
            if (qp_has_suffix(line, "=", 1)) {
                line.pop_back();
                bool ok = false;
                if (qp_has_prefix_bytes(rightStripped, "\n", 1) || qp_has_prefix_bytes(rightStripped, "\r\n", 2)) ok = true;
                else if (rightStripped.empty() && r->srcEOF && r->inpos >= r->inbuf.size()) {
                    ok = true;
                }
                if (!ok) {
                    r->rerr = new_error(std::string("quotedprintable: invalid bytes after =: ") + qp_quote_bytes(rightStripped));
                }
            } else if (hasLF) {
                if (hasCR) {
                    line.push_back('\r');
                    line.push_back('\n');
                } else {
                    line.push_back('\n');
                }
            }
            r->line = std::move(line);
            r->linepos = 0;
        }
        while (r->linepos < r->line.size() && total < n) {
            std::uint8_t b = r->line[r->linepos];
            if (b == '=') {
                auto [hb, err] = qp_read_hex_byte(r->line, r->linepos + 1);
                if (!err.nil) {
                    if (r->line.size() >= r->linepos + 2 && r->line[r->linepos + 1] != '\r' && r->line[r->linepos + 1] != '\n') {
                        b = '=';
                    } else {
                        if (total > 0) return std::make_tuple((std::int64_t)total, Error{});
                        return std::make_tuple(std::int64_t(0), err.nil ? io_eof() : err);
                    }
                } else {
                    b = hb;
                    r->linepos += 2;
                }
            } else if (b == '\t' || b == '\r' || b == '\n') {
            } else if (b >= 0x80) {
            } else if (b < ' ' || b > '~') {
                if (total > 0) return std::make_tuple((std::int64_t)total, Error{});
                char msg[64];
                std::snprintf(msg, sizeof(msg), "quotedprintable: invalid unescaped byte 0x%02x in body", (unsigned)b);
                return std::make_tuple(std::int64_t(0), new_error(msg));
            }
            dst[total++] = b;
            r->linepos += 1;
        }
    }
    return std::make_tuple((std::int64_t)total, Error{});
}

inline std::tuple<std::int64_t, Error> quotedprintable_read(QPReader* r, const Slice<std::uint8_t>& p) {
    if (p.len == 0) return std::make_tuple(std::int64_t(0), Error{});
    return quotedprintable_reader_read_raw(r, p.buf->data() + p.off, (std::size_t)p.len);
}

inline std::tuple<std::int64_t, Error> io_read_raw(QPReader* r, void* data, std::size_t n) {
    return quotedprintable_reader_read_raw(r, data, n);
}

// writer
struct QPWriter {
    bool Binary = false;
    IoWriteFn w = nullptr;
    std::size_t i = 0;
    std::uint8_t line[78];
    bool cr = false;
};

inline Error qp_flush(QPWriter* w) {
    if (w == nullptr) return new_error("quotedprintable: writer is nil");
    if (w->i == 0) return Error{};
    auto [n, err] = w->w(w->line, w->i);
    (void)n;
    if (!err.nil) return err;
    w->i = 0;
    return Error{};
}

inline Error qp_insert_crlf(QPWriter* w) {
    w->line[w->i++] = '\r';
    w->line[w->i++] = '\n';
    return qp_flush(w);
}

inline Error qp_insert_soft_line_break(QPWriter* w) {
    w->line[w->i++] = '=';
    return qp_insert_crlf(w);
}

inline bool qp_is_whitespace_b(std::uint8_t b) { return b == ' ' || b == '\t'; }

inline Error qp_encode_byte(QPWriter* w, std::uint8_t b) {
    if (76 - 1 - (int)w->i < 3) {
        if (Error err = qp_insert_soft_line_break(w); !err.nil) return err;
    }
    const char* upperhex = "0123456789ABCDEF";
    w->line[w->i++] = '=';
    w->line[w->i++] = (std::uint8_t)upperhex[b >> 4];
    w->line[w->i++] = (std::uint8_t)upperhex[b & 0x0f];
    return Error{};
}

inline Error qp_check_last_byte(QPWriter* w) {
    if (w->i == 0) return Error{};
    std::uint8_t b = w->line[w->i - 1];
    if (qp_is_whitespace_b(b)) {
        w->i--;
        return qp_encode_byte(w, b);
    }
    return Error{};
}

inline Error qp_write_chunk(QPWriter* w, const std::uint8_t* p, std::size_t len) {
    for (std::size_t k = 0; k < len; ++k) {
        std::uint8_t b = p[k];
        if (b == '\n' || b == '\r') {
            if (w->cr && b == '\n') { w->cr = false; continue; }
            if (b == '\r') w->cr = true;
            if (Error err = qp_check_last_byte(w); !err.nil) return err;
            if (Error err = qp_insert_crlf(w); !err.nil) return err;
            continue;
        }
        if (w->i == 76 - 1) {
            if (Error err = qp_insert_soft_line_break(w); !err.nil) return err;
        }
        w->line[w->i++] = b;
        w->cr = false;
    }
    return Error{};
}

template <typename W>
inline QPWriter* quotedprintable_new_writer(W* sink) {
    QPWriter* w = new QPWriter();
    w->w = io_writer_fn(sink);
    return w;
}

inline std::tuple<std::int64_t, Error> quotedprintable_write(QPWriter* w, const Slice<std::uint8_t>& p) {
    if (w == nullptr) return std::make_tuple(std::int64_t(0), new_error("quotedprintable: writer is nil"));
    const std::uint8_t* data = p.len > 0 ? p.buf->data() + p.off : nullptr;
    std::size_t n = 0;
    std::size_t len = p.len > 0 ? (std::size_t)p.len : 0;
    for (std::size_t i = 0; i < len; ++i) {
        std::uint8_t b = data[i];
        bool simple = (b >= '!' && b <= '~' && b != '=');
        if (simple) continue;
        if (qp_is_whitespace_b(b) || (!w->Binary && (b == '\n' || b == '\r'))) continue;

        if (i > n) {
            if (Error err = qp_write_chunk(w, data + n, i - n); !err.nil) return std::make_tuple((std::int64_t)n, err);
            n = i;
        }
        if (Error err = qp_encode_byte(w, b); !err.nil) return std::make_tuple((std::int64_t)n, err);
        n++;
    }
    if (n == len) return std::make_tuple((std::int64_t)n, Error{});
    if (Error err = qp_write_chunk(w, data + n, len - n); !err.nil) return std::make_tuple((std::int64_t)n, err);
    return std::make_tuple((std::int64_t)len, Error{});
}

inline std::tuple<std::int64_t, Error> io_write_raw(QPWriter* w, const void* data, std::size_t n) {
    if (n == 0) return std::make_tuple(std::int64_t(0), Error{});
    auto buf = std::make_shared<std::vector<std::uint8_t>>((std::size_t)n);
    if (n > 0) std::memcpy(buf->data(), data, n);
    return quotedprintable_write(w, Slice<std::uint8_t>(buf, 0, (std::int64_t)n, (std::int64_t)n));
}

inline Error quotedprintable_close(QPWriter* w) {
    if (w == nullptr) return new_error("quotedprintable: writer is nil");
    if (Error err = qp_check_last_byte(w); !err.nil) return err;
    return qp_flush(w);
}

} // namespace gocpp
