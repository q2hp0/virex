#ifndef GOCPP_STD_COMPRESS_COMPRESS_HPP
#define GOCPP_STD_COMPRESS_COMPRESS_HPP

// compress/flate, compress/zlib, and compress/gzip support for c++ emitted by
// the go to c++ compiler.
//
// the deflate decoder is a direct implementation of rfc 1951: stored, fixed,
// and dynamic huffman blocks, decoded with a canonical code table built the
// same way zlib's puff reference does. inflate runs eagerly when a reader is
// constructed, because the subset has no io.Reader interface values; the
// decoded bytes are then handed out through Read, and a body error is sticky.
//
// the writers emit stored (uncompressed) deflate blocks. that is a valid
// deflate stream for any decoder, including go's, and it keeps the writer
// small and dependency free. levels are accepted and validated but do not
// change the encoding.


#include <array>
#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <tuple>
#include <vector>

namespace gocpp {

// a reader materializes the whole decoded stream in memory, so every append
// is bounded by a caller configurable cap. 64 MiB is the default, matching the
// largest payload a typical Go program reads in one go.
inline constexpr std::size_t compress_default_max_output =
    64u * 1024u * 1024u;

inline Error compress_output_limit() {
    return new_error(std::string("flate: decompressed data too large"));
}

// true when current + extra fits in max_output without wrapping around.
inline bool compress_output_fits(std::size_t current, std::size_t extra,
                                 std::size_t max_output) {
    return extra <= max_output && current <= max_output - extra;
}

// ------------------------------------------------------------- inflate core

struct InflateBits {
    const std::uint8_t* in = nullptr;
    std::size_t size = 0;
    std::size_t pos = 0;
    std::uint32_t bitbuf = 0;
    int bitcnt = 0;
    bool bad = false;
};

// bits reads need bits, least significant bit first, from the deflate stream.
inline std::uint32_t inflate_bits(InflateBits& b, int need) {
    std::uint32_t val = b.bitbuf;
    while (b.bitcnt < need) {
        if (b.pos >= b.size) {
            b.bad = true;
            return 0;
        }
        val |= static_cast<std::uint32_t>(b.in[b.pos]) << b.bitcnt;
        b.pos += 1;
        b.bitcnt += 8;
    }
    b.bitbuf = val >> need;
    b.bitcnt -= need;
    const std::uint32_t mask = (1u << need) - 1u;
    return val & mask;
}

struct InflateHuff {
    std::array<short, 16> count{};
    std::array<short, 320> symbol{};
};

// build counts the code lengths and fills the canonical symbol order. a
// negative return means the code is over subscribed; a positive return is the
// number of unused codes, which is legal for an incomplete tree.
inline int inflate_huff_build(InflateHuff& h, const std::uint8_t* length,
                              int n) {
    h.count.fill(0);
    h.symbol.fill(0);
    int i = 0;
    while (i < n) {
        h.count[length[i]] += 1;
        i += 1;
    }
    if (h.count[0] == n) {
        return 0;
    }
    int left = 1;
    int len = 1;
    while (len <= 15) {
        left <<= 1;
        left -= h.count[len];
        if (left < 0) {
            return -1;
        }
        len += 1;
    }
    std::array<int, 16> offs{};
    offs[1] = 0;
    len = 1;
    while (len < 15) {
        offs[len + 1] = offs[len] + h.count[len];
        len += 1;
    }
    i = 0;
    while (i < n) {
        const int l = length[i];
        if (l != 0) {
            h.symbol[offs[l]] = static_cast<short>(i);
            offs[l] += 1;
        }
        i += 1;
    }
    return left;
}

// decode walks the canonical table one bit at a time. -1 means the stream
// ended or the code was invalid.
inline int inflate_decode(InflateBits& b, const InflateHuff& h) {
    int code = 0;
    int first = 0;
    int index = 0;
    int len = 1;
    while (len <= 15) {
        const std::uint32_t bit = inflate_bits(b, 1);
        if (b.bad) {
            return -1;
        }
        code |= static_cast<int>(bit);
        const int count = h.count[len];
        if (code - count < first) {
            return h.symbol[static_cast<std::size_t>(index + (code - first))];
        }
        index += count;
        first += count;
        first <<= 1;
        code <<= 1;
        len += 1;
    }
    return -1;
}

inline constexpr std::uint16_t inflate_len_base[29] = {
    3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
    35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
inline constexpr std::uint8_t inflate_len_extra[29] = {
    0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
    3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
inline constexpr std::uint16_t inflate_dist_base[30] = {
    1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129,
    193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097,
    6145, 8193, 12289, 16385, 24577};
inline constexpr std::uint8_t inflate_dist_extra[30] = {
    0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6,
    6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};

inline Error compress_corrupt() {
    return new_error(std::string("flate: corrupt input"));
}

inline const InflateHuff& inflate_fixed_lit() {
    static const InflateHuff table = [] {
        InflateHuff h;
        std::array<std::uint8_t, 288> lengths{};
        std::size_t i = 0;
        while (i < 144) {
            lengths[i] = 8;
            i += 1;
        }
        while (i < 256) {
            lengths[i] = 9;
            i += 1;
        }
        while (i < 280) {
            lengths[i] = 7;
            i += 1;
        }
        while (i < 288) {
            lengths[i] = 8;
            i += 1;
        }
        inflate_huff_build(h, lengths.data(), 288);
        return h;
    }();
    return table;
}

inline const InflateHuff& inflate_fixed_dist() {
    static const InflateHuff table = [] {
        InflateHuff h;
        std::array<std::uint8_t, 30> lengths{};
        lengths.fill(5);
        inflate_huff_build(h, lengths.data(), 30);
        return h;
    }();
    return table;
}

// inflate_decode_codes runs one huffman block body until the end-of-block
// symbol. the return value is an error, or a default Error on success. every
// append is checked against max_output before it can grow out.
inline Error inflate_decode_codes(InflateBits& b, const InflateHuff& lit,
                                  const InflateHuff& dist,
                                  std::vector<std::uint8_t>& out,
                                  std::size_t max_output =
                                      compress_default_max_output) {
    for (;;) {
        const int sym = inflate_decode(b, lit);
        if (sym < 0) {
            if (b.bad) {
                return io_err_unexpected_eof();
            }
            return compress_corrupt();
        }
        if (sym < 256) {
            if (!compress_output_fits(out.size(), 1, max_output)) {
                return compress_output_limit();
            }
            out.push_back(static_cast<std::uint8_t>(sym));
            continue;
        }
        if (sym == 256) {
            return Error{};
        }
        if (sym > 285) {
            return compress_corrupt();
        }
        const int li = sym - 257;
        std::uint32_t length = inflate_len_base[li];
        const int lextra = inflate_len_extra[li];
        if (lextra > 0) {
            const std::uint32_t extra = inflate_bits(b, lextra);
            if (b.bad) {
                return io_err_unexpected_eof();
            }
            length += extra;
        }
        const int dsym = inflate_decode(b, dist);
        if (dsym < 0) {
            if (b.bad) {
                return io_err_unexpected_eof();
            }
            return compress_corrupt();
        }
        if (dsym > 29) {
            return compress_corrupt();
        }
        std::uint32_t d = inflate_dist_base[dsym];
        const int dextra = inflate_dist_extra[dsym];
        if (dextra > 0) {
            const std::uint32_t extra = inflate_bits(b, dextra);
            if (b.bad) {
                return io_err_unexpected_eof();
            }
            d += extra;
        }
        if (d > out.size()) {
            return new_error(std::string("flate: invalid distance too far "
                                         "back"));
        }
        // bound the whole repeat up front, so a short back-reference cannot
        // expand into an unbounded allocation one byte at a time.
        if (!compress_output_fits(out.size(),
                                  static_cast<std::size_t>(length),
                                  max_output)) {
            return compress_output_limit();
        }
        // copy one byte at a time so a distance shorter than the length
        // repeats the pattern, exactly as deflate specifies.
        std::size_t from = out.size() - d;
        std::uint32_t k = 0;
        while (k < length) {
            out.push_back(out[from]);
            from += 1;
            k += 1;
        }
    }
}

// inflate_raw decodes one raw deflate stream starting at byte offset start.
// used receives the byte offset just past the final block, so a container
// format can find its trailer. partial output stays in out on error. the
// decoded bytes never exceed max_output.
inline Error inflate_raw(const std::uint8_t* in, std::size_t size,
                         std::size_t start, std::vector<std::uint8_t>& out,
                         std::size_t& used,
                         std::size_t max_output =
                             compress_default_max_output) {
    InflateBits b;
    b.in = in;
    b.size = size;
    b.pos = start;
    bool final = false;
    while (!final) {
        const std::uint32_t header = inflate_bits(b, 3);
        if (b.bad) {
            return io_err_unexpected_eof();
        }
        final = (header & 1u) != 0;
        const int type = static_cast<int>((header >> 1) & 3u);
        if (type == 0) {
            b.bitbuf = 0;
            b.bitcnt = 0;
            if (b.pos + 4 > b.size) {
                return io_err_unexpected_eof();
            }
            const std::uint32_t len = static_cast<std::uint32_t>(in[b.pos])
                | (static_cast<std::uint32_t>(in[b.pos + 1]) << 8);
            const std::uint32_t nlen = static_cast<std::uint32_t>(in[b.pos + 2])
                | (static_cast<std::uint32_t>(in[b.pos + 3]) << 8);
            b.pos += 4;
            if ((len ^ 0xffffu) != nlen) {
                return compress_corrupt();
            }
            if (b.pos + len > b.size) {
                return io_err_unexpected_eof();
            }
            if (!compress_output_fits(out.size(),
                                      static_cast<std::size_t>(len),
                                      max_output)) {
                return compress_output_limit();
            }
            out.insert(out.end(), in + b.pos, in + b.pos + len);
            b.pos += len;
            continue;
        }
        if (type == 1) {
            const Error err = inflate_decode_codes(
                b, inflate_fixed_lit(), inflate_fixed_dist(), out, max_output);
            if (!err.nil) {
                return err;
            }
            continue;
        }
        if (type == 2) {
            const int hlit = static_cast<int>(inflate_bits(b, 5)) + 257;
            const int hdist = static_cast<int>(inflate_bits(b, 5)) + 1;
            const int hclen = static_cast<int>(inflate_bits(b, 4)) + 4;
            if (b.bad) {
                return io_err_unexpected_eof();
            }
            static const int order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5,
                                          11, 4, 12, 3, 13, 2, 14, 1, 15};
            std::array<std::uint8_t, 19> code_lengths{};
            int i = 0;
            while (i < hclen) {
                code_lengths[static_cast<std::size_t>(order[i])] =
                    static_cast<std::uint8_t>(inflate_bits(b, 3));
                i += 1;
            }
            if (b.bad) {
                return io_err_unexpected_eof();
            }
            InflateHuff lencode;
            if (inflate_huff_build(lencode, code_lengths.data(), 19) < 0) {
                return compress_corrupt();
            }
            std::vector<std::uint8_t> lengths(
                static_cast<std::size_t>(hlit + hdist), 0);
            const int total = hlit + hdist;
            i = 0;
            while (i < total) {
                const int sym = inflate_decode(b, lencode);
                if (sym < 0) {
                    if (b.bad) {
                        return io_err_unexpected_eof();
                    }
                    return compress_corrupt();
                }
                if (sym < 16) {
                    lengths[static_cast<std::size_t>(i)] =
                        static_cast<std::uint8_t>(sym);
                    i += 1;
                    continue;
                }
                std::uint8_t value = 0;
                int repeat = 0;
                if (sym == 16) {
                    if (i == 0) {
                        return compress_corrupt();
                    }
                    value = lengths[static_cast<std::size_t>(i - 1)];
                    repeat = 3 + static_cast<int>(inflate_bits(b, 2));
                } else if (sym == 17) {
                    repeat = 3 + static_cast<int>(inflate_bits(b, 3));
                } else {
                    repeat = 11 + static_cast<int>(inflate_bits(b, 7));
                }
                if (b.bad) {
                    return io_err_unexpected_eof();
                }
                if (i + repeat > total) {
                    return compress_corrupt();
                }
                while (repeat > 0) {
                    lengths[static_cast<std::size_t>(i)] = value;
                    i += 1;
                    repeat -= 1;
                }
            }
            InflateHuff lit;
            InflateHuff dist;
            if (inflate_huff_build(lit, lengths.data(), hlit) < 0) {
                return compress_corrupt();
            }
            if (inflate_huff_build(dist, lengths.data() + hlit, hdist) < 0) {
                return compress_corrupt();
            }
            const Error err = inflate_decode_codes(b, lit, dist, out,
                                                    max_output);
            if (!err.nil) {
                return err;
            }
            continue;
        }
        return compress_corrupt();
    }
    used = b.pos;
    return Error{};
}

// ----------------------------------------------------------- compress reader

// kind selects the container framing around the deflate stream.
inline constexpr int compress_kind_flate = 0;
inline constexpr int compress_kind_zlib = 1;
inline constexpr int compress_kind_gzip = 2;

struct CompressReader {
    int kind = compress_kind_flate;
    std::vector<std::uint8_t> data;
    std::size_t pos = 0;
    Error term;
    bool closed = false;
    bool multistream = false;
    std::size_t max_output = compress_default_max_output;
    // gzip members after the first are decoded on demand, so Multistream can
    // still be turned off after the reader is built.
    std::vector<std::uint8_t> raw;
    std::size_t next_pos = 0;
    // gzip header fields, exposed through Reader.Header in go.
    std::string name;
    std::string comment;
    std::uint32_t mod_time = 0;
    std::uint8_t os = 255;
};

inline void compress_reader_check(const CompressReader* r) {
    if (r == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
}

inline Error compress_reader_closed() {
    return new_error(std::string("flate: closed reader"));
}

inline Error compress_bad_header(const std::string& text) {
    return new_error(text);
}

// read_all_raw drains any concrete source into a byte vector.
template <typename Src>
inline std::tuple<std::vector<std::uint8_t>, Error> compress_read_all_raw(
    Src* src) {
    std::vector<std::uint8_t> out;
    std::uint8_t chunk[65536];
    for (;;) {
        auto [n, err] = io_read_raw(src, chunk, sizeof(chunk));
        if (n < 0 || n > static_cast<std::int64_t>(sizeof(chunk))) {
            return std::make_tuple(
                std::move(out),
                new_error(std::string("flate: invalid read result")));
        }
        if (n > 0) {
            out.insert(out.end(), chunk,
                       chunk + static_cast<std::size_t>(n));
        }
        if (!err.nil) {
            if (err.ident == -1) {
                break;
            }
            return std::make_tuple(std::move(out), err);
        }
        if (n == 0) {
            break;
        }
    }
    return std::make_tuple(std::move(out), Error{});
}

// gzip_header parses one member header. it returns the byte offset of the
// deflate body and fills the metadata fields.
inline Error compress_gzip_header(const std::vector<std::uint8_t>& in,
                                  std::size_t& pos,
                                  CompressReader& out) {
    if (pos + 10 > in.size()) {
        return io_err_unexpected_eof();
    }
    if (in[pos] != 0x1f || in[pos + 1] != 0x8b || in[pos + 2] != 8) {
        return compress_bad_header(std::string("gzip: invalid header"));
    }
    const std::uint8_t flg = in[pos + 3];
    out.mod_time = static_cast<std::uint32_t>(in[pos + 4])
        | (static_cast<std::uint32_t>(in[pos + 5]) << 8)
        | (static_cast<std::uint32_t>(in[pos + 6]) << 16)
        | (static_cast<std::uint32_t>(in[pos + 7]) << 24);
    out.os = in[pos + 9];
    const std::size_t header_start = pos;
    pos += 10;
    if ((flg & 4u) != 0) {
        if (pos + 2 > in.size()) {
            return io_err_unexpected_eof();
        }
        const std::size_t xlen = static_cast<std::size_t>(in[pos])
            | (static_cast<std::size_t>(in[pos + 1]) << 8);
        pos += 2;
        if (pos + xlen > in.size()) {
            return io_err_unexpected_eof();
        }
        pos += xlen;
    }
    if ((flg & 8u) != 0) {
        std::string name;
        while (pos < in.size() && in[pos] != 0) {
            name.push_back(static_cast<char>(in[pos]));
            pos += 1;
        }
        if (pos >= in.size()) {
            return io_err_unexpected_eof();
        }
        pos += 1;
        out.name = name;
    }
    if ((flg & 16u) != 0) {
        std::string comment;
        while (pos < in.size() && in[pos] != 0) {
            comment.push_back(static_cast<char>(in[pos]));
            pos += 1;
        }
        if (pos >= in.size()) {
            return io_err_unexpected_eof();
        }
        pos += 1;
        out.comment = comment;
    }
    if ((flg & 2u) != 0) {
        if (pos + 2 > in.size()) {
            return io_err_unexpected_eof();
        }
        // the header crc is the low 16 bits of the crc32 of every header
        // byte up to but not including the crc itself.
        const std::uint32_t want = static_cast<std::uint32_t>(in[pos])
            | (static_cast<std::uint32_t>(in[pos + 1]) << 8);
        auto buf = std::make_shared<std::vector<std::uint8_t>>(
            in.begin() + static_cast<std::ptrdiff_t>(header_start),
            in.begin() + static_cast<std::ptrdiff_t>(pos));
        const std::uint32_t got = crc32_checksum(
            Slice<std::uint8_t>(buf, 0, buf->size(), buf->size()),
            crc32_table_ieee());
        if ((got & 0xffffu) != want) {
            return compress_bad_header(std::string("gzip: invalid header"));
        }
        pos += 2;
    }
    return Error{};
}

inline std::uint32_t compress_le32(const std::vector<std::uint8_t>& in,
                                   std::size_t pos) {
    return static_cast<std::uint32_t>(in[pos])
        | (static_cast<std::uint32_t>(in[pos + 1]) << 8)
        | (static_cast<std::uint32_t>(in[pos + 2]) << 16)
        | (static_cast<std::uint32_t>(in[pos + 3]) << 24);
}

inline std::uint32_t compress_be32(const std::vector<std::uint8_t>& in,
                                   std::size_t pos) {
    return (static_cast<std::uint32_t>(in[pos]) << 24)
        | (static_cast<std::uint32_t>(in[pos + 1]) << 16)
        | (static_cast<std::uint32_t>(in[pos + 2]) << 8)
        | static_cast<std::uint32_t>(in[pos + 3]);
}

inline Slice<std::uint8_t> compress_byte_slice(
    const std::vector<std::uint8_t>& in) {
    auto buf = std::make_shared<std::vector<std::uint8_t>>(in);
    return Slice<std::uint8_t>(buf, 0, buf->size(), buf->size());
}

// gzip_member inflates one member and validates its crc32 and isize. end
// receives the byte offset just past the member trailer. the accumulated
// output, including earlier members, never exceeds max_output.
inline Error compress_gzip_member(const std::vector<std::uint8_t>& in,
                                  std::size_t pos, std::vector<std::uint8_t>& out,
                                  std::size_t& end,
                                  std::size_t max_output =
                                      compress_default_max_output) {
    std::size_t used = 0;
    const std::size_t base = out.size();
    std::size_t room = 0;
    if (max_output >= base) {
        room = max_output - base;
    }
    const Error err = inflate_raw(in.data(), in.size(), pos, out, used, room);
    if (!err.nil) {
        return err;
    }
    if (used + 8 > in.size()) {
        return io_err_unexpected_eof();
    }
    const std::uint32_t want_crc = compress_le32(in, used);
    const std::uint32_t want_size = compress_le32(in, used + 4);
    auto member = std::make_shared<std::vector<std::uint8_t>>(
        out.begin() + static_cast<std::ptrdiff_t>(base), out.end());
    const std::uint32_t got_crc = crc32_checksum(
        Slice<std::uint8_t>(member, 0, member->size(), member->size()),
        crc32_table_ieee());
    if (got_crc != want_crc) {
        return new_error(std::string("gzip: invalid checksum"));
    }
    if (static_cast<std::uint32_t>(member->size()) != want_size) {
        return new_error(std::string("gzip: invalid checksum"));
    }
    end = used + 8;
    return Error{};
}

// gzip_next decodes the member starting at next_pos. an exhausted input is
// not an error: the caller treats it as a clean end of stream.
inline Error compress_gzip_next(CompressReader* r) {
    if (r->next_pos >= r->raw.size()) {
        return io_eof();
    }
    std::size_t pos = r->next_pos;
    const Error herr = compress_gzip_header(r->raw, pos, *r);
    if (!herr.nil) {
        return herr;
    }
    std::size_t end = 0;
    const Error berr = compress_gzip_member(r->raw, pos, r->data, end,
                                            r->max_output);
    if (!berr.nil) {
        return berr;
    }
    r->next_pos = end;
    return Error{};
}

template <typename Src>
inline std::tuple<CompressReader*, Error> compress_reader_new(
    int kind, Src* src, bool multistream,
    std::size_t max_output = compress_default_max_output) {
    auto [raw, rerr] = compress_read_all_raw(src);
    if (!rerr.nil) {
        return std::make_tuple(static_cast<CompressReader*>(nullptr), rerr);
    }
    CompressReader* r = new CompressReader();
    r->kind = kind;
    r->multistream = multistream;
    r->max_output = max_output;
    if (kind == compress_kind_flate) {
        std::size_t used = 0;
        const Error err = inflate_raw(raw.data(), raw.size(), 0, r->data,
                                      used, max_output);
        if (!err.nil) {
            r->term = err;
        }
        return std::make_tuple(r, Error{});
    }
    if (kind == compress_kind_zlib) {
        if (raw.size() < 2) {
            delete r;
            return std::make_tuple(static_cast<CompressReader*>(nullptr),
                                   io_err_unexpected_eof());
        }
        const std::uint32_t cmf = raw[0];
        const std::uint32_t flg = raw[1];
        if ((cmf & 0x0fu) != 8 || ((cmf << 8) + flg) % 31 != 0
            || (flg & 0x20u) != 0) {
            delete r;
            return std::make_tuple(static_cast<CompressReader*>(nullptr),
                                   compress_bad_header(
                                       std::string("zlib: invalid header")));
        }
        std::size_t used = 0;
        const Error err = inflate_raw(raw.data(), raw.size(), 2, r->data,
                                      used, max_output);
        if (!err.nil) {
            r->term = err;
            return std::make_tuple(r, Error{});
        }
        if (used + 4 > raw.size()) {
            r->term = io_err_unexpected_eof();
            return std::make_tuple(r, Error{});
        }
        const std::uint32_t want = compress_be32(raw, used);
        const std::uint32_t got = adler32_checksum(compress_byte_slice(r->data));
        if (want != got) {
            r->term = new_error(std::string("zlib: invalid checksum"));
        }
        return std::make_tuple(r, Error{});
    }
    std::size_t pos = 0;
    const Error herr = compress_gzip_header(raw, pos, *r);
    if (!herr.nil) {
        delete r;
        return std::make_tuple(static_cast<CompressReader*>(nullptr), herr);
    }
    r->raw = raw;
    std::size_t end = 0;
    const Error berr = compress_gzip_member(raw, pos, r->data, end,
                                            max_output);
    if (!berr.nil) {
        r->term = berr;
        r->next_pos = raw.size();
    } else {
        r->next_pos = end;
    }
    return std::make_tuple(r, Error{});
}

inline std::tuple<std::int64_t, Error> compress_reader_read(
    CompressReader* r, const Slice<std::uint8_t>& p) {
    compress_reader_check(r);
    if (r->closed) {
        return std::make_tuple(std::int64_t(0), compress_reader_closed());
    }
    // a gzip stream may hold several members; decode the next one only when
    // the current member has been fully consumed.
    while (r->pos >= r->data.size() && r->kind == compress_kind_gzip
           && r->multistream && r->term.nil
           && r->next_pos < r->raw.size()) {
        const Error err = compress_gzip_next(r);
        if (!err.nil) {
            if (err.ident == -1) {
                break;
            }
            r->term = err;
            break;
        }
    }
    const std::size_t avail = r->data.size() - r->pos;
    if (avail == 0) {
        if (!r->term.nil) {
            return std::make_tuple(std::int64_t(0), r->term);
        }
        return std::make_tuple(std::int64_t(0), io_eof());
    }
    std::size_t n = p.len;
    if (n > avail) {
        n = avail;
    }
    std::memcpy(p.buf->data() + p.off, r->data.data() + r->pos, n);
    r->pos += n;
    return std::make_tuple(static_cast<std::int64_t>(n), Error{});
}

inline Error compress_reader_close(CompressReader* r) {
    compress_reader_check(r);
    r->closed = true;
    return Error{};
}

inline void compress_reader_multistream(CompressReader* r, bool on) {
    compress_reader_check(r);
    r->multistream = on;
}

template <typename Src>
inline Error compress_reader_reset(CompressReader* r, Src* src,
                                   std::size_t max_output =
                                       static_cast<std::size_t>(-1)) {
    compress_reader_check(r);
    if (max_output == static_cast<std::size_t>(-1)) {
        max_output = r->max_output;
    }
    auto [raw, rerr] = compress_read_all_raw(src);
    if (!rerr.nil) {
        return rerr;
    }
    CompressReader fresh;
    fresh.kind = r->kind;
    fresh.multistream = r->multistream;
    fresh.max_output = max_output;
    Error err{};
    if (fresh.kind == compress_kind_flate) {
        std::size_t used = 0;
        err = inflate_raw(raw.data(), raw.size(), 0, fresh.data, used,
                          max_output);
    } else if (fresh.kind == compress_kind_zlib) {
        if (raw.size() < 2) {
            return io_err_unexpected_eof();
        }
        const std::uint32_t cmf = raw[0];
        const std::uint32_t flg = raw[1];
        if ((cmf & 0x0fu) != 8 || ((cmf << 8) + flg) % 31 != 0
            || (flg & 0x20u) != 0) {
            return compress_bad_header(std::string("zlib: invalid header"));
        }
        std::size_t used = 0;
        err = inflate_raw(raw.data(), raw.size(), 2, fresh.data, used,
                          max_output);
        if (err.nil) {
            if (used + 4 > raw.size()) {
                err = io_err_unexpected_eof();
            } else if (compress_be32(raw, used)
                       != adler32_checksum(compress_byte_slice(fresh.data))) {
                err = new_error(std::string("zlib: invalid checksum"));
            }
        }
    } else {
        std::size_t pos = 0;
        const Error herr = compress_gzip_header(raw, pos, fresh);
        if (!herr.nil) {
            return herr;
        }
        fresh.raw = raw;
        std::size_t end = 0;
        err = compress_gzip_member(raw, pos, fresh.data, end, max_output);
        if (err.nil) {
            fresh.next_pos = end;
        } else {
            fresh.next_pos = raw.size();
        }
    }
    r->data = std::move(fresh.data);
    r->pos = 0;
    r->term = err;
    r->closed = false;
    r->max_output = max_output;
    r->raw = std::move(fresh.raw);
    r->next_pos = fresh.next_pos;
    r->name = fresh.name;
    r->comment = fresh.comment;
    r->mod_time = fresh.mod_time;
    r->os = fresh.os;
    return Error{};
}

// ----------------------------------------------------------- compress writer

struct CompressWriter {
    int kind = compress_kind_flate;
    std::function<std::tuple<std::int64_t, Error>(const void*, std::size_t)>
        sink;
    std::vector<std::uint8_t> pending;
    bool closed = false;
    bool wrote_header = false;
    std::uint32_t adler = 1;
    std::uint32_t crc = 0;
    std::uint64_t total = 0;
    Error term;
};

inline void compress_writer_check(const CompressWriter* w) {
    if (w == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
}

inline Error compress_writer_closed() {
    return new_error(std::string("flate: closed writer"));
}

inline std::uint32_t compress_adler_update(std::uint32_t adler,
                                           const std::uint8_t* data,
                                           std::size_t n) {
    std::uint32_t a = adler & 0xffffu;
    std::uint32_t b = (adler >> 16) & 0xffffu;
    std::size_t i = 0;
    while (i < n) {
        a += data[i];
        if (a >= 65521u) {
            a -= 65521u;
        }
        b += a;
        if (b >= 65521u) {
            b -= 65521u;
        }
        i += 1;
    }
    return (b << 16) | a;
}

inline std::uint32_t compress_crc_update(std::uint32_t crc,
                                         const std::uint8_t* data,
                                         std::size_t n) {
    const Crc32Table* tab = crc32_table_ieee();
    std::uint32_t c = ~crc;
    std::size_t i = 0;
    while (i < n) {
        c = tab->t[(c ^ data[i]) & 0xffu] ^ (c >> 8);
        i += 1;
    }
    return ~c;
}

// emit_stored writes one stored deflate block. final selects the BFINAL bit.
inline void compress_emit_stored(std::vector<std::uint8_t>& out,
                                 const std::uint8_t* data, std::size_t n,
                                 bool final) {
    out.push_back(final ? 0x01 : 0x00);
    const std::uint16_t len = static_cast<std::uint16_t>(n & 0xffffu);
    const std::uint16_t nlen = static_cast<std::uint16_t>(~len);
    out.push_back(static_cast<std::uint8_t>(len & 0xffu));
    out.push_back(static_cast<std::uint8_t>((len >> 8) & 0xffu));
    out.push_back(static_cast<std::uint8_t>(nlen & 0xffu));
    out.push_back(static_cast<std::uint8_t>((nlen >> 8) & 0xffu));
    if (n > 0) {
        out.insert(out.end(), data, data + n);
    }
}

// compress_emit_pending turns the buffered plain bytes into stored blocks and
// writes them to the sink. final closes the deflate stream.
inline Error compress_emit_pending(CompressWriter* w, bool final) {
    std::vector<std::uint8_t> out;
    std::size_t pos = 0;
    while (pos < w->pending.size()) {
        std::size_t n = w->pending.size() - pos;
        if (n > 65535) {
            n = 65535;
        }
        const bool last = final && pos + n == w->pending.size();
        compress_emit_stored(out, w->pending.data() + pos, n, last);
        pos += n;
    }
    if (final && w->pending.empty()) {
        compress_emit_stored(out, nullptr, 0, true);
    }
    w->pending.clear();
    if (!out.empty()) {
        auto [n, err] = w->sink(out.data(), out.size());
        (void)n;
        if (!err.nil) {
            return err;
        }
    }
    return Error{};
}

inline Error compress_writer_header(CompressWriter* w) {
    if (w->wrote_header) {
        return Error{};
    }
    w->wrote_header = true;
    std::vector<std::uint8_t> h;
    if (w->kind == compress_kind_zlib) {
        h.push_back(0x78);
        h.push_back(0x9c);
    } else if (w->kind == compress_kind_gzip) {
        h.push_back(0x1f);
        h.push_back(0x8b);
        h.push_back(8);
        h.push_back(0);
        h.push_back(0);
        h.push_back(0);
        h.push_back(0);
        h.push_back(0);
        h.push_back(0);
        h.push_back(255);
    }
    if (h.empty()) {
        return Error{};
    }
    auto [n, err] = w->sink(h.data(), h.size());
    (void)n;
    return err;
}

inline std::tuple<std::int64_t, Error> compress_writer_write(
    CompressWriter* w, const Slice<std::uint8_t>& p) {
    compress_writer_check(w);
    if (w->closed) {
        return std::make_tuple(std::int64_t(0), compress_writer_closed());
    }
    if (!w->term.nil) {
        return std::make_tuple(std::int64_t(0), w->term);
    }
    const Error herr = compress_writer_header(w);
    if (!herr.nil) {
        w->term = herr;
        return std::make_tuple(std::int64_t(0), herr);
    }
    const std::uint8_t* data = p.buf->data() + p.off;
    w->pending.insert(w->pending.end(), data, data + p.len);
    w->total += p.len;
    if (w->kind == compress_kind_zlib) {
        w->adler = compress_adler_update(w->adler, data, p.len);
    } else if (w->kind == compress_kind_gzip) {
        w->crc = compress_crc_update(w->crc, data, p.len);
    }
    return std::make_tuple(static_cast<std::int64_t>(p.len), Error{});
}

inline Error compress_writer_flush(CompressWriter* w) {
    compress_writer_check(w);
    if (w->closed) {
        return compress_writer_closed();
    }
    if (!w->term.nil) {
        return w->term;
    }
    const Error herr = compress_writer_header(w);
    if (!herr.nil) {
        w->term = herr;
        return herr;
    }
    return compress_emit_pending(w, false);
}

inline Error compress_writer_close(CompressWriter* w) {
    compress_writer_check(w);
    if (w->closed) {
        return compress_writer_closed();
    }
    w->closed = true;
    if (!w->term.nil) {
        return w->term;
    }
    const Error herr = compress_writer_header(w);
    if (!herr.nil) {
        return herr;
    }
    Error err = compress_emit_pending(w, true);
    if (!err.nil) {
        return err;
    }
    std::vector<std::uint8_t> trailer;
    if (w->kind == compress_kind_zlib) {
        trailer.push_back(static_cast<std::uint8_t>((w->adler >> 24) & 0xffu));
        trailer.push_back(static_cast<std::uint8_t>((w->adler >> 16) & 0xffu));
        trailer.push_back(static_cast<std::uint8_t>((w->adler >> 8) & 0xffu));
        trailer.push_back(static_cast<std::uint8_t>(w->adler & 0xffu));
    } else if (w->kind == compress_kind_gzip) {
        const std::uint32_t size = static_cast<std::uint32_t>(w->total);
        trailer.push_back(static_cast<std::uint8_t>(w->crc & 0xffu));
        trailer.push_back(static_cast<std::uint8_t>((w->crc >> 8) & 0xffu));
        trailer.push_back(static_cast<std::uint8_t>((w->crc >> 16) & 0xffu));
        trailer.push_back(static_cast<std::uint8_t>((w->crc >> 24) & 0xffu));
        trailer.push_back(static_cast<std::uint8_t>(size & 0xffu));
        trailer.push_back(static_cast<std::uint8_t>((size >> 8) & 0xffu));
        trailer.push_back(static_cast<std::uint8_t>((size >> 16) & 0xffu));
        trailer.push_back(static_cast<std::uint8_t>((size >> 24) & 0xffu));
    }
    if (!trailer.empty()) {
        auto [n, serr] = w->sink(trailer.data(), trailer.size());
        (void)n;
        if (!serr.nil) {
            return serr;
        }
    }
    return Error{};
}

template <typename Sink>
inline CompressWriter* compress_writer_new(int kind, Sink* sink) {
    CompressWriter* w = new CompressWriter();
    w->kind = kind;
    w->sink = [sink](const void* data, std::size_t len) {
        return io_write_raw(sink, data, len);
    };
    return w;
}

template <typename Sink>
inline Error compress_writer_reset(CompressWriter* w, Sink* sink) {
    compress_writer_check(w);
    w->sink = [sink](const void* data, std::size_t len) {
        return io_write_raw(sink, data, len);
    };
    w->pending.clear();
    w->closed = false;
    w->wrote_header = false;
    w->adler = 1;
    w->crc = 0;
    w->total = 0;
    w->term = Error{};
    return Error{};
}

// ------------------------------------------------------- io and fmt bridging

inline std::tuple<std::int64_t, Error> io_read_raw(CompressReader* r,
                                                   void* data,
                                                   std::size_t len) {
    auto buf = std::make_shared<std::vector<std::uint8_t>>(len);
    Slice<std::uint8_t> p(buf, 0, len, len);
    auto [n, err] = compress_reader_read(r, p);
    if (n > 0) {
        std::memcpy(data, buf->data(), static_cast<std::size_t>(n));
    }
    return std::make_tuple(n, err);
}

inline std::tuple<std::int64_t, Error> io_write_raw(CompressWriter* w,
                                                    const void* data,
                                                    std::size_t len) {
    auto buf = std::make_shared<std::vector<std::uint8_t>>(
        static_cast<const std::uint8_t*>(data),
        static_cast<const std::uint8_t*>(data) + len);
    Slice<std::uint8_t> p(buf, 0, len, len);
    return compress_writer_write(w, p);
}

inline std::tuple<Slice<std::uint8_t>, Error> io_read_all(CompressReader* r) {
    constexpr std::size_t max_read_all = 256u * 1024u * 1024u;
    compress_reader_check(r);
    std::vector<std::uint8_t> out;
    std::uint8_t chunk[65536];
    for (;;) {
        auto [n, err] = io_read_raw(r, chunk, sizeof(chunk));
        if (n > 0) {
            const std::size_t nn = static_cast<std::size_t>(n);
            if (out.size() > max_read_all - nn) {
                return std::make_tuple(compress_byte_slice(out),
                                       new_error("io.ReadAll: output too large"));
            }
            out.insert(out.end(), chunk, chunk + nn);
        }
        if (!err.nil) {
            if (err.ident == -1) {
                break;
            }
            return std::make_tuple(Slice<std::uint8_t>(), err);
        }
        if (n == 0) {
            break;
        }
    }
    return std::make_tuple(compress_byte_slice(out), Error{});
}

inline std::tuple<std::int64_t, Error> io_write_string(CompressWriter* w,
                                                       const std::string& s) {
    return compress_writer_write(
        w, compress_byte_slice(
               std::vector<std::uint8_t>(s.begin(), s.end())));
}

// a generic io.Copy over any pair of concrete streams. the non-template
// overloads above stay the preferred candidates for their exact pairs.
template <typename Dst, typename Src>
inline std::tuple<std::int64_t, Error> io_copy(Dst* dst, Src* src) {
    return io_copy_loop(
        [src](void* data, std::size_t len) {
            return io_read_raw(src, data, len);
        },
        [dst](const void* data, std::size_t len) {
            return io_write_raw(dst, data, len);
        });
}

inline std::tuple<std::int64_t, Error> fmt_fprint(CompressWriter* w,
                                                  const std::string& text) {
    return compress_writer_write(
        w, compress_byte_slice(std::vector<std::uint8_t>(text.begin(),
                                                         text.end())));
}

inline std::tuple<std::int64_t, Error> fmt_fprintln(CompressWriter* w,
                                                    const std::string& text) {
    return fmt_fprint(w, text + "\n");
}

template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprintf(CompressWriter* w,
                                                   const std::string& fmt,
                                                   const Args&... args) {
    return fmt_fprint(w, sprintf(fmt, args...));
}

} // namespace gocpp

#endif // GOCPP_STD_COMPRESS_COMPRESS_HPP
