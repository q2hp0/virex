#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

namespace gocpp {

// order constants match compress/lzw in go: LSB=0, MSB=1.
inline constexpr std::int64_t lzw_order_lsb = 0;
inline constexpr std::int64_t lzw_order_msb = 1;

struct LzwReader {
    IoReadFn src = nullptr;
    int order = 0;
    int litWidth = 8;
    bool valid = false;
    bool closed = false;
    bool eof = false;
    Error err = nullptr;

    // bit reader
    std::vector<std::uint8_t> inbuf;
    std::size_t inpos = 0;
    std::uint64_t bits = 0;
    int nbits = 0;
    bool srcEOF = false;

    // decoder state
    std::uint32_t clear = 0;
    std::uint32_t eofCode = 0;
    std::uint32_t hi = 0;
    std::uint32_t overflow = 0;
    std::uint32_t lastCode = 0;
    std::vector<std::uint8_t> lastOut;
    std::vector<std::vector<std::uint8_t>> table;
    int width = 0;
    bool first = true;
    bool sawClear = false;

    // decoded output pending
    std::vector<std::uint8_t> out;
    std::size_t outpos = 0;
};

inline Error lzw_err_lit_width() { return new_error("lzw: litWidth out of range"); }

inline void lzw_reader_reset_dict(LzwReader* r) {
    r->width = 1 + r->litWidth;
    r->clear = 1u << (unsigned)r->litWidth;
    r->eofCode = r->clear + 1;
    r->hi = r->eofCode + 1;
    r->overflow = 1u << (unsigned)r->width;
    r->lastCode = 0;
    r->lastOut.clear();
    r->table.assign(r->hi, std::vector<std::uint8_t>());
    for (std::uint32_t i = 0; i < r->clear; ++i) r->table[i] = std::vector<std::uint8_t>(1, (std::uint8_t)i);
    r->first = true;
}

template <typename R>
inline LzwReader* lzw_new_reader(R* src, std::int64_t order, std::int64_t litWidth) {
    LzwReader* r = new LzwReader();
    r->src = io_reader_fn(src);
    r->order = (int)order;
    r->litWidth = (int)litWidth;
    r->inbuf.reserve(4096);
    if (litWidth < 2 || litWidth > 8) {
        r->err = lzw_err_lit_width();
        r->valid = false;
        r->closed = true;
    } else {
        r->valid = true;
        lzw_reader_reset_dict(r);
    }
    return r;
}

inline bool lzw_reader_fill(LzwReader* r, int need) {
    while (r->nbits < need) {
        if (r->inpos >= r->inbuf.size()) {
            if (r->srcEOF) return false;
            r->inbuf.assign(4096, 0);
            auto [n, err] = r->src(r->inbuf.data(), r->inbuf.size());
            if (n < 0) n = 0;
            r->inbuf.resize((std::size_t)n);
            r->inpos = 0;
            if (n == 0) {
                r->srcEOF = true;
                if (!err.is_nil() && !errors_is(err, io_eof())) r->err = err;
                return false;
            }
            if (!err.is_nil() && !errors_is(err, io_eof())) {
                // keep data but remember error
            }
        }
        std::uint8_t b = r->inbuf[r->inpos++];
        if (r->order == 0) { // LSB
            r->bits |= (std::uint64_t)b << r->nbits;
        } else { // MSB
            r->bits = (r->bits << 8) | (std::uint64_t)b;
        }
        r->nbits += 8;
    }
    return true;
}

inline bool lzw_reader_read_code(LzwReader* r, std::uint32_t& code) {
    if (!lzw_reader_fill(r, r->width)) return false;
    if (r->order == 0) {
        std::uint64_t mask = (r->width >= 64) ? ~0ull : ((1ull << r->width) - 1ull);
        code = (std::uint32_t)(r->bits & mask);
        r->bits >>= r->width;
        r->nbits -= r->width;
    } else {
        int shift = r->nbits - r->width;
        std::uint64_t mask = (r->width >= 64) ? ~0ull : ((1ull << r->width) - 1ull);
        code = (std::uint32_t)((r->bits >> shift) & mask);
        r->nbits -= r->width;
        if (r->nbits == 0) r->bits = 0;
        else r->bits &= (1ull << r->nbits) - 1ull;
    }
    return true;
}

inline Error lzw_decode_error() { return new_error("lzw: invalid code"); }

inline std::tuple<std::int64_t, Error> lzw_reader_read(LzwReader* r, void* data, std::size_t n) {
    if (r == nullptr) return std::make_tuple(std::int64_t(0), new_error("file already closed"));
    if (!r->valid && !r->err.is_nil()) return std::make_tuple(std::int64_t(0), Error(r->err));
    if (!r->err.is_nil() && r->outpos >= r->out.size()) return std::make_tuple(std::int64_t(0), Error(r->err));
    if (r->eof && r->outpos >= r->out.size()) return std::make_tuple(std::int64_t(0), io_eof());
    std::uint8_t* dst = static_cast<std::uint8_t*>(data);
    std::size_t total = 0;
    while (total < n) {
        if (r->outpos < r->out.size()) {
            std::size_t m = std::min(n - total, r->out.size() - r->outpos);
            std::memcpy(dst + total, r->out.data() + r->outpos, m);
            r->outpos += m;
            total += m;
            if (r->outpos == r->out.size()) { r->out.clear(); r->outpos = 0; }
            continue;
        }
        if (r->eof) break;
        if (!r->err.is_nil()) break;

        std::uint32_t code = 0;
        if (!lzw_reader_read_code(r, code)) {
            if (!r->err.is_nil()) {
                if (total > 0) return std::make_tuple((std::int64_t)total, (Error)nullptr);
                return std::make_tuple(std::int64_t(0), Error(r->err));
            }
            // go's lzw reader returns io.ErrUnexpectedEOF on truncated stream in many cases,
            // but sometimes io.EOF; be tolerant: if nothing decoded, EOF.
            r->eof = true;
            break;
        }
        if (code == r->clear) {
            lzw_reader_reset_dict(r);
            continue;
        }
        if (code == r->eofCode) {
            r->eof = true;
            break;
        }
        if (code > r->hi || (code == r->hi && r->first)) {
            r->err = lzw_decode_error();
            if (total > 0) return std::make_tuple((std::int64_t)total, (Error)nullptr);
            return std::make_tuple(std::int64_t(0), Error(r->err));
        }

        std::vector<std::uint8_t> cur;
        if (code < r->table.size()) {
            cur = r->table[code];
        } else if (code == r->hi && !r->lastOut.empty()) {
            cur = r->lastOut;
            cur.push_back(r->lastOut[0]);
        } else {
            r->err = lzw_decode_error();
            if (total > 0) return std::make_tuple((std::int64_t)total, (Error)nullptr);
            return std::make_tuple(std::int64_t(0), Error(r->err));
        }

        if (!r->first) {
            std::vector<std::uint8_t> entry = r->lastOut;
            entry.push_back(cur[0]);
            if (r->hi < r->overflow) {
                if (r->hi >= r->table.size()) r->table.resize(r->hi + 1);
                r->table[r->hi] = std::move(entry);
                r->hi++;
            } else if (r->width < 12) {
                r->width++;
                r->overflow = 1u << (unsigned)r->width;
                if (r->hi >= r->table.size()) r->table.resize(r->hi + 1);
                r->table[r->hi] = std::move(entry);
                r->hi++;
            } else {
                // table full, no new entries
            }
        }
        r->lastOut = cur;
        r->out = cur;
        r->outpos = 0;
        r->first = false;
    }
    if (total > 0) return std::make_tuple((std::int64_t)total, (Error)nullptr);
    if (!r->err.is_nil()) return std::make_tuple(std::int64_t(0), Error(r->err));
    if (r->eof) return std::make_tuple(std::int64_t(0), io_eof());
    return std::make_tuple(std::int64_t(0), Error{});
}

inline Error lzw_reader_close(LzwReader* r) {
    if (r == nullptr) return new_error("file already closed");
    r->closed = true;
    return nullptr;
}

// ---------------- writer ----------------

struct LzwWriter {
    IoWriteFn dst = nullptr;
    int order = 0;
    int litWidth = 8;
    bool valid = false;
    bool closed = false;
    Error err = nullptr;

    std::uint32_t clear = 0;
    std::uint32_t eofCode = 0;
    std::uint32_t hi = 0;
    std::uint32_t overflow = 0;
    int width = 0;

    // dictionary: key (prefix<<8 | byte) -> code
    std::unordered_map<std::uint64_t, std::uint32_t> table;
    bool haveW = false;
    std::uint32_t w = 0;

    std::vector<std::uint8_t> outbuf;
    std::uint64_t bits = 0;
    int nbits = 0;
};

inline void lzw_writer_emit(LzwWriter* w, std::uint32_t code) {
    if (w->order == 0) {
        w->bits |= (std::uint64_t)code << w->nbits;
        w->nbits += w->width;
        while (w->nbits >= 8) {
            w->outbuf.push_back((std::uint8_t)(w->bits & 0xff));
            w->bits >>= 8;
            w->nbits -= 8;
        }
    } else {
        w->bits = (w->bits << w->width) | (std::uint64_t)code;
        w->nbits += w->width;
        while (w->nbits >= 8) {
            int shift = w->nbits - 8;
            w->outbuf.push_back((std::uint8_t)((w->bits >> shift) & 0xff));
            w->nbits -= 8;
            if (w->nbits == 0) w->bits = 0;
            else w->bits &= (1ull << w->nbits) - 1ull;
        }
    }
}

inline Error lzw_writer_flush_buf(LzwWriter* w) {
    if (w->outbuf.empty()) return nullptr;
    auto [n, err] = w->dst(w->outbuf.data(), w->outbuf.size());
    (void)n;
    w->outbuf.clear();
    if (!err.is_nil()) return err;
    return nullptr;
}

inline void lzw_writer_reset(LzwWriter* w) {
    w->width = 1 + w->litWidth;
    w->clear = 1u << (unsigned)w->litWidth;
    w->eofCode = w->clear + 1;
    w->hi = w->eofCode + 1;
    w->overflow = 1u << (unsigned)w->width;
    w->table.clear();
    w->haveW = false;
    w->w = 0;
}

template <typename W>
inline LzwWriter* lzw_new_writer(W* dst, std::int64_t order, std::int64_t litWidth) {
    LzwWriter* w = new LzwWriter();
    w->dst = io_writer_fn(dst);
    w->order = (int)order;
    w->litWidth = (int)litWidth;
    if (litWidth < 2 || litWidth > 8) {
        w->err = lzw_err_lit_width();
        w->valid = false;
        w->closed = true;
    } else {
        w->valid = true;
        lzw_writer_reset(w);
        lzw_writer_emit(w, w->clear);
        w->err = lzw_writer_flush_buf(w);
        if (!w->err.is_nil()) { w->valid = false; w->closed = true; }
    }
    return w;
}

inline std::tuple<std::int64_t, Error> lzw_writer_write(LzwWriter* w, const void* data, std::size_t n) {
    if (w == nullptr) return std::make_tuple(std::int64_t(0), new_error("file already closed"));
    if (!w->valid || w->closed) {
        if (!w->err.is_nil()) return std::make_tuple(std::int64_t(0), Error(w->err));
        return std::make_tuple(std::int64_t(0), new_error("file already closed"));
    }
    const std::uint8_t* p = static_cast<const std::uint8_t*>(data);
    for (std::size_t i = 0; i < n; ++i) {
        std::uint8_t c = p[i];
        if (!w->haveW) {
            w->w = c;
            w->haveW = true;
            continue;
        }
        std::uint64_t key = ((std::uint64_t)w->w << 8) | c;
        auto it = w->table.find(key);
        if (it != w->table.end()) {
            w->w = it->second;
        } else {
            lzw_writer_emit(w, w->w);
            if (w->hi < 4096) {
                // add to table
                if (w->hi < w->overflow) {
                    w->table[key] = w->hi++;
                } else if (w->width < 12) {
                    w->width++;
                    w->overflow = 1u << (unsigned)w->width;
                    w->table[key] = w->hi++;
                } else {
                    // table full: Go's implementation writes clear and resets
                    lzw_writer_emit(w, w->clear);
                    w->err = lzw_writer_flush_buf(w);
                    if (!w->err.is_nil()) return std::make_tuple((std::int64_t)i, Error(w->err));
                    lzw_writer_reset(w);
                }
            } else {
                lzw_writer_emit(w, w->clear);
                w->err = lzw_writer_flush_buf(w);
                if (!w->err.is_nil()) return std::make_tuple((std::int64_t)i, Error(w->err));
                lzw_writer_reset(w);
            }
            w->w = c;
        }
    }
    w->err = lzw_writer_flush_buf(w);
    if (!w->err.is_nil()) return std::make_tuple((std::int64_t)n, Error(w->err));
    return std::make_tuple((std::int64_t)n, (Error)nullptr);
}

inline Error lzw_writer_close(LzwWriter* w) {
    if (w == nullptr) return new_error("file already closed");
    if (w->closed) return nullptr;
    if (w->valid) {
        if (w->haveW) lzw_writer_emit(w, w->w);
        lzw_writer_emit(w, w->eofCode);
        // pad bits for MSB/LSB? flush remaining
        if (w->nbits > 0) {
            if (w->order == 0) {
                w->outbuf.push_back((std::uint8_t)(w->bits & 0xff));
            } else {
                w->outbuf.push_back((std::uint8_t)((w->bits << (8 - w->nbits)) & 0xff));
            }
            w->bits = 0; w->nbits = 0;
        }
        w->err = lzw_writer_flush_buf(w);
    }
    w->closed = true;
    return w->err;
}

// convenience helpers matching gocpp io/read/write patterns used elsewhere
inline std::tuple<std::int64_t, Error> lzw_read(LzwReader* r, const Slice<std::uint8_t>& p) {
    if (p.len == 0) return std::make_tuple(std::int64_t(0), Error{});
    return lzw_reader_read(r, p.buf->data() + p.off, p.len);
}
inline std::tuple<std::int64_t, Error> lzw_write(LzwWriter* w, const Slice<std::uint8_t>& p) {
    if (p.len == 0) return std::make_tuple(std::int64_t(0), Error{});
    return lzw_writer_write(w, p.buf->data() + p.off, p.len);
}
inline Error lzw_close(LzwReader* r) { return lzw_reader_close(r); }
inline Error lzw_close(LzwWriter* w) { return lzw_writer_close(w); }

// io dispatch bridges
inline std::tuple<std::int64_t, Error> io_read_raw(LzwReader* r, void* data, std::size_t n) { return lzw_reader_read(r, data, n); }
inline std::tuple<std::int64_t, Error> io_write_raw(LzwWriter* w, const void* data, std::size_t n) { return lzw_writer_write(w, data, n); }

} // namespace gocpp
