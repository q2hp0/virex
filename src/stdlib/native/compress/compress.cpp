#include "stdlib/native/compress/compress.h"

#include "common/checksum.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace virex {
namespace compressx {

namespace {

// fixed huffman codes are used for every compressed block. the tables below
// are the length and distance alphabets from rfc 1951.
const int length_base[29] = {
    3,  4,  5,  6,  7,  8,  9,  10,  11,  13,  15,  17,  19,  23, 27,
    31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258,
};

const int length_extra[29] = {
    0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,
    2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0,
};

const int distance_base[30] = {
    1,    2,    3,    4,    5,    7,    9,    13,   17,   25,
    33,   49,   65,   97,   129,  193,  257,  385,  513,  769,
    1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577,
};

const int distance_extra[30] = {
    0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6,
    6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13,
};

const int chain_limit[10] = {0, 4, 8, 16, 32, 64, 128, 256, 512, 1024};

constexpr std::size_t window_size = 32768;
constexpr int min_match = 3;
constexpr int max_match = 258;
constexpr int hash_bits = 15;
constexpr std::size_t hash_size = std::size_t{1} << hash_bits;

class bit_writer {
public:
    // plain values go out least significant bit first, which is how deflate
    // stores lengths, distances and stored block headers.
    void put(std::uint32_t value, int bits) {
        bits_ |= static_cast<std::uint64_t>(
                     value & ((std::uint32_t{1} << bits) - 1))
                 << count_;
        count_ += bits;
        while (count_ >= 8) {
            out_.push_back(static_cast<char>(bits_ & 0xff));
            bits_ >>= 8;
            count_ -= 8;
        }
    }

    // huffman codes are packed starting with their most significant bit even
    // though the byte stream is filled from the least significant end.
    void put_code(std::uint32_t code, int bits) {
        for (int i = bits - 1; i >= 0; --i) {
            put((code >> i) & 1u, 1);
        }
    }

    void align() {
        if (count_ > 0) {
            put(0, 8 - count_);
        }
    }

    std::string finish() {
        align();
        return std::move(out_);
    }

private:
    std::string out_;
    std::uint64_t bits_ = 0;
    int count_ = 0;
};

void emit_symbol(bit_writer& writer, unsigned symbol) {
    if (symbol <= 143) {
        writer.put_code(0x30 + symbol, 8);
    } else if (symbol <= 255) {
        writer.put_code(0x190 + symbol - 144, 9);
    } else if (symbol <= 279) {
        writer.put_code(symbol - 256, 7);
    } else {
        writer.put_code(0xc0 + symbol - 280, 8);
    }
}

void emit_match(bit_writer& writer, int length, int distance) {
    int code = 28;
    while (code > 0 && length < length_base[code]) {
        --code;
    }
    emit_symbol(writer, static_cast<unsigned>(257 + code));
    if (length_extra[code] > 0) {
        writer.put(static_cast<std::uint32_t>(length - length_base[code]),
                   length_extra[code]);
    }
    int dcode = 29;
    while (dcode > 0 && distance < distance_base[dcode]) {
        --dcode;
    }
    writer.put_code(static_cast<std::uint32_t>(dcode), 5);
    if (distance_extra[dcode] > 0) {
        writer.put(static_cast<std::uint32_t>(distance - distance_base[dcode]),
                   distance_extra[dcode]);
    }
}

void deflate_stored(const std::string& input, bit_writer& writer) {
    std::size_t pos = 0;
    do {
        const std::size_t left = input.size() - pos;
        const std::size_t chunk = left < 65535 ? left : 65535;
        const bool last = pos + chunk == input.size();
        writer.put(last ? 1u : 0u, 1);
        writer.put(0, 2);
        writer.align();
        const std::uint32_t len = static_cast<std::uint32_t>(chunk);
        writer.put(len, 16);
        writer.put((~len) & 0xffffu, 16);
        for (std::size_t i = 0; i < chunk; ++i) {
            writer.put(static_cast<unsigned char>(input[pos + i]), 8);
        }
        pos += chunk;
    } while (pos < input.size());
}

void deflate_fixed(const std::string& input, int level, bit_writer& writer) {
    writer.put(1, 1);
    writer.put(1, 2);

    const std::size_t size = input.size();
    std::vector<int> head(hash_size, -1);
    std::vector<int> previous(size, -1);

    auto hash_at = [&](std::size_t at) {
        return (static_cast<std::uint32_t>(
                    static_cast<unsigned char>(input[at]))
                << 10) ^
               (static_cast<std::uint32_t>(
                    static_cast<unsigned char>(input[at + 1]))
                << 5) ^
               static_cast<std::uint32_t>(
                   static_cast<unsigned char>(input[at + 2]));
    };

    auto insert = [&](std::size_t at) {
        if (at + 2 >= size) {
            return;
        }
        const std::uint32_t slot = hash_at(at) & (hash_size - 1);
        previous[at] = head[slot];
        head[slot] = static_cast<int>(at);
    };

    const int chain = chain_limit[level];
    std::size_t at = 0;
    while (at < size) {
        int best = 0;
        int best_distance = 0;
        if (at + 2 < size) {
            best = 2;
            const std::size_t oldest =
                at > window_size ? at - window_size : 0;
            int candidate = head[hash_at(at) & (hash_size - 1)];
            int steps = chain;
            while (candidate >= 0 &&
                   static_cast<std::size_t>(candidate) >= oldest &&
                   steps-- > 0) {
                if (input[static_cast<std::size_t>(candidate) +
                          static_cast<std::size_t>(best)] ==
                    input[at + static_cast<std::size_t>(best)]) {
                    const int cap = static_cast<int>(
                        size - at < static_cast<std::size_t>(max_match)
                            ? size - at
                            : static_cast<std::size_t>(max_match));
                    int len = 0;
                    while (len < cap &&
                           input[static_cast<std::size_t>(candidate) +
                                 static_cast<std::size_t>(len)] ==
                               input[at + static_cast<std::size_t>(len)]) {
                        ++len;
                    }
                    if (len > best) {
                        best = len;
                        best_distance = static_cast<int>(
                            at - static_cast<std::size_t>(candidate));
                        if (best == max_match) {
                            break;
                        }
                    }
                }
                candidate =
                    previous[static_cast<std::size_t>(candidate)];
            }
        }

        if (best >= min_match) {
            emit_match(writer, best, best_distance);
            insert(at);
            for (std::size_t i = at + 1;
                 i < at + static_cast<std::size_t>(best); ++i) {
                insert(i);
            }
            at += static_cast<std::size_t>(best);
        } else {
            emit_symbol(writer, static_cast<unsigned char>(input[at]));
            insert(at);
            ++at;
        }
    }
    emit_symbol(writer, 256);
}

class bit_reader {
public:
    bit_reader(const std::string& input, std::size_t start)
        : input_(input), pos_(start) {}

    bool get(int bits, std::uint32_t& out) {
        while (count_ < bits) {
            if (pos_ >= input_.size()) {
                return false;
            }
            bits_ |= static_cast<std::uint64_t>(
                         static_cast<unsigned char>(input_[pos_]))
                     << count_;
            ++pos_;
            count_ += 8;
        }
        out = static_cast<std::uint32_t>(
            bits_ & ((std::uint64_t{1} << bits) - 1));
        bits_ >>= bits;
        count_ -= bits;
        return true;
    }

    void align() {
        bits_ = 0;
        count_ = 0;
    }

    std::size_t pos() const { return pos_; }

private:
    const std::string& input_;
    std::size_t pos_;
    std::uint64_t bits_ = 0;
    int count_ = 0;
};

struct huffman {
    int count[16] = {0};
    std::vector<int> symbol;

    bool build(const std::vector<int>& lengths, const char* what,
               std::string& error) {
        for (int& item : count) {
            item = 0;
        }
        symbol.clear();
        for (int length : lengths) {
            if (length < 0 || length > 15) {
                error = std::string(what) + " code length is out of range";
                return false;
            }
            if (length > 0) {
                ++count[length];
            }
        }
        int left = 1;
        for (int length = 1; length <= 15; ++length) {
            left <<= 1;
            left -= count[length];
            if (left < 0) {
                error = std::string(what) +
                        " code lengths are over-subscribed";
                return false;
            }
        }
        int offsets[16] = {0};
        for (int length = 1; length < 15; ++length) {
            offsets[length + 1] = offsets[length] + count[length];
        }
        symbol.assign(
            static_cast<std::size_t>(offsets[15] + count[15]), 0);
        for (std::size_t i = 0; i < lengths.size(); ++i) {
            if (lengths[i] > 0) {
                symbol[static_cast<std::size_t>(offsets[lengths[i]]++)] =
                    static_cast<int>(i);
            }
        }
        return true;
    }
};

int decode_symbol(bit_reader& reader, const huffman& tree, bool& ok) {
    int code = 0;
    int first = 0;
    int index = 0;
    for (int length = 1; length <= 15; ++length) {
        std::uint32_t bit = 0;
        if (!reader.get(1, bit)) {
            ok = false;
            return -1;
        }
        code |= static_cast<int>(bit);
        const int count = tree.count[length];
        if (code - first < count) {
            return tree.symbol[static_cast<std::size_t>(
                index + code - first)];
        }
        index += count;
        first = (first + count) << 1;
        code <<= 1;
    }
    ok = false;
    return -1;
}

bool append_byte(std::string& out, char byte, std::string& error) {
    if (out.size() >= max_output) {
        error = "output is larger than the limit";
        return false;
    }
    out.push_back(byte);
    return true;
}

const huffman& fixed_literals() {
    static const huffman tree = [] {
        std::vector<int> lengths(288, 0);
        for (int i = 0; i <= 143; ++i) {
            lengths[static_cast<std::size_t>(i)] = 8;
        }
        for (int i = 144; i <= 255; ++i) {
            lengths[static_cast<std::size_t>(i)] = 9;
        }
        for (int i = 256; i <= 279; ++i) {
            lengths[static_cast<std::size_t>(i)] = 7;
        }
        for (int i = 280; i <= 287; ++i) {
            lengths[static_cast<std::size_t>(i)] = 8;
        }
        huffman built;
        std::string error;
        built.build(lengths, "fixed literal", error);
        return built;
    }();
    return tree;
}

const huffman& fixed_distances() {
    static const huffman tree = [] {
        std::vector<int> lengths(32, 5);
        huffman built;
        std::string error;
        built.build(lengths, "fixed distance", error);
        return built;
    }();
    return tree;
}

bool inflate_codes(bit_reader& reader, const huffman& literals,
                   const huffman& distances, std::string& out,
                   std::size_t stream_start, std::string& error) {
    while (true) {
        bool ok = true;
        const int symbol = decode_symbol(reader, literals, ok);
        if (!ok) {
            error = "truncated or invalid literal code";
            return false;
        }
        if (symbol < 256) {
            if (!append_byte(out, static_cast<char>(symbol), error)) {
                return false;
            }
            continue;
        }
        if (symbol == 256) {
            return true;
        }
        if (symbol < 257 || symbol > 285) {
            error = "length symbol is reserved";
            return false;
        }
        const int lcode = symbol - 257;
        std::uint32_t extra = 0;
        if (length_extra[lcode] > 0 &&
            !reader.get(length_extra[lcode], extra)) {
            error = "truncated length extra bits";
            return false;
        }
        const std::size_t length =
            static_cast<std::size_t>(length_base[lcode]) + extra;

        const int dsymbol = decode_symbol(reader, distances, ok);
        if (!ok || dsymbol < 0 || dsymbol > 29) {
            error = "invalid distance code";
            return false;
        }
        extra = 0;
        if (distance_extra[dsymbol] > 0 &&
            !reader.get(distance_extra[dsymbol], extra)) {
            error = "truncated distance extra bits";
            return false;
        }
        const std::size_t distance =
            static_cast<std::size_t>(distance_base[dsymbol]) + extra;
        if (distance > out.size() - stream_start) {
            error = "distance reaches before the stream";
            return false;
        }
        for (std::size_t i = 0; i < length; ++i) {
            if (!append_byte(out, out[out.size() - distance], error)) {
                return false;
            }
        }
    }
}

bool read_dynamic_trees(bit_reader& reader, huffman& literals,
                        huffman& distances, std::string& error) {
    std::uint32_t hlit_bits = 0;
    std::uint32_t hdist_bits = 0;
    std::uint32_t hclen_bits = 0;
    if (!reader.get(5, hlit_bits) || !reader.get(5, hdist_bits) ||
        !reader.get(4, hclen_bits)) {
        error = "truncated dynamic block header";
        return false;
    }
    const std::size_t hlit = 257 + hlit_bits;
    const std::size_t hdist = 1 + hdist_bits;
    const std::size_t hclen = 4 + hclen_bits;

    static const int order[19] = {16, 17, 18, 0, 8,  7, 9,  6, 10, 5,
                                  11, 4,  12, 3, 13, 2, 14, 1, 15};
    std::vector<int> code_lengths(19, 0);
    for (std::size_t i = 0; i < hclen; ++i) {
        std::uint32_t bits = 0;
        if (!reader.get(3, bits)) {
            error = "truncated code length header";
            return false;
        }
        code_lengths[static_cast<std::size_t>(order[i])] =
            static_cast<int>(bits);
    }
    huffman code_tree;
    if (!code_tree.build(code_lengths, "code length", error)) {
        return false;
    }

    const std::size_t total = hlit + hdist;
    std::vector<int> lengths(total, 0);
    std::size_t at = 0;
    while (at < total) {
        bool ok = true;
        const int symbol = decode_symbol(reader, code_tree, ok);
        if (!ok) {
            error = "truncated or invalid code length symbol";
            return false;
        }
        if (symbol <= 15) {
            lengths[at++] = symbol;
            continue;
        }
        int repeat = 0;
        int value = 0;
        std::uint32_t extra = 0;
        if (symbol == 16) {
            if (at == 0) {
                error = "repeat code without a previous length";
                return false;
            }
            if (!reader.get(2, extra)) {
                error = "truncated repeat length";
                return false;
            }
            value = lengths[at - 1];
            repeat = 3 + static_cast<int>(extra);
        } else if (symbol == 17) {
            if (!reader.get(3, extra)) {
                error = "truncated zero repeat";
                return false;
            }
            repeat = 3 + static_cast<int>(extra);
        } else if (symbol == 18) {
            if (!reader.get(7, extra)) {
                error = "truncated long zero repeat";
                return false;
            }
            repeat = 11 + static_cast<int>(extra);
        } else {
            error = "reserved code length symbol";
            return false;
        }
        if (static_cast<std::size_t>(repeat) > total - at) {
            error = "code length repeat overruns the table";
            return false;
        }
        for (int i = 0; i < repeat; ++i) {
            lengths[at++] = value;
        }
    }

    if (lengths[256] == 0) {
        error = "dynamic block has no end of block code";
        return false;
    }
    std::vector<int> literal_lengths(lengths.begin(),
                                     lengths.begin() +
                                         static_cast<std::ptrdiff_t>(hlit));
    std::vector<int> distance_lengths(
        lengths.begin() + static_cast<std::ptrdiff_t>(hlit), lengths.end());
    if (!literals.build(literal_lengths, "literal", error)) {
        return false;
    }
    if (!distances.build(distance_lengths, "distance", error)) {
        return false;
    }
    return true;
}

bool inflate_stream(const std::string& input, std::size_t start,
                    std::size_t& end, std::string& out, std::string& error) {
    bit_reader reader(input, start);
    const std::size_t stream_start = out.size();
    bool last = false;
    while (!last) {
        std::uint32_t last_bit = 0;
        std::uint32_t type = 0;
        if (!reader.get(1, last_bit) || !reader.get(2, type)) {
            error = "truncated deflate block header";
            return false;
        }
        last = last_bit != 0;
        if (type == 0) {
            reader.align();
            std::uint32_t length = 0;
            std::uint32_t inverse = 0;
            if (!reader.get(16, length) || !reader.get(16, inverse)) {
                error = "truncated stored block header";
                return false;
            }
            if ((length ^ 0xffffu) != inverse) {
                error = "stored block length does not match its inverse";
                return false;
            }
            for (std::uint32_t i = 0; i < length; ++i) {
                std::uint32_t byte = 0;
                if (!reader.get(8, byte)) {
                    error = "truncated stored block data";
                    return false;
                }
                if (!append_byte(out, static_cast<char>(byte), error)) {
                    return false;
                }
            }
        } else if (type == 1) {
            if (!inflate_codes(reader, fixed_literals(), fixed_distances(),
                               out, stream_start, error)) {
                return false;
            }
        } else if (type == 2) {
            huffman literals;
            huffman distances;
            if (!read_dynamic_trees(reader, literals, distances, error)) {
                return false;
            }
            if (!inflate_codes(reader, literals, distances, out,
                               stream_start, error)) {
                return false;
            }
        } else {
            error = "block type 3 is reserved";
            return false;
        }
    }
    reader.align();
    end = reader.pos();
    return true;
}

bool read_u16_le(const std::string& input, std::size_t at,
                 std::uint32_t& out) {
    if (at + 2 > input.size()) {
        return false;
    }
    out = static_cast<std::uint32_t>(
              static_cast<unsigned char>(input[at])) |
          (static_cast<std::uint32_t>(
               static_cast<unsigned char>(input[at + 1]))
           << 8);
    return true;
}

bool read_u32_le(const std::string& input, std::size_t at,
                 std::uint32_t& out) {
    if (at + 4 > input.size()) {
        return false;
    }
    out = 0;
    for (int i = 3; i >= 0; --i) {
        out = (out << 8) | static_cast<unsigned char>(
                               input[at + static_cast<std::size_t>(i)]);
    }
    return true;
}

bool read_u32_be(const std::string& input, std::size_t at,
                 std::uint32_t& out) {
    if (at + 4 > input.size()) {
        return false;
    }
    out = 0;
    for (int i = 0; i < 4; ++i) {
        out = (out << 8) | static_cast<unsigned char>(
                               input[at + static_cast<std::size_t>(i)]);
    }
    return true;
}

void append_u32_le(std::string& out, std::uint32_t value) {
    for (int i = 0; i < 4; ++i) {
        out.push_back(static_cast<char>((value >> (8 * i)) & 0xff));
    }
}

void append_u32_be(std::string& out, std::uint32_t value) {
    for (int i = 3; i >= 0; --i) {
        out.push_back(static_cast<char>((value >> (8 * i)) & 0xff));
    }
}

} // namespace

bool deflate(const std::string& input, int level, std::string& out,
             std::string& error) {
    out.clear();
    error.clear();
    if (level < 0 || level > 9) {
        error = "level must be between 0 and 9";
        return false;
    }
    bit_writer writer;
    if (level == 0) {
        deflate_stored(input, writer);
    } else {
        deflate_fixed(input, level, writer);
    }
    out = writer.finish();
    return true;
}

bool inflate(const std::string& input, std::string& out,
             std::string& error) {
    out.clear();
    error.clear();
    std::size_t end = 0;
    if (!inflate_stream(input, 0, end, out, error)) {
        out.clear();
        return false;
    }
    if (end != input.size()) {
        out.clear();
        error = "trailing data after the deflate stream";
        return false;
    }
    return true;
}

bool zlib_compress(const std::string& input, int level, std::string& out,
                   std::string& error) {
    std::string body;
    if (!deflate(input, level, body, error)) {
        out.clear();
        return false;
    }
    const unsigned flag = level <= 1   ? 0x01
                          : level <= 5 ? 0x5e
                          : level <= 8 ? 0x9c
                                       : 0xda;
    out.clear();
    out.reserve(body.size() + 6);
    out.push_back(static_cast<char>(0x78));
    out.push_back(static_cast<char>(flag));
    out += body;
    append_u32_be(out, ::virex::adler32_of(input.data(), input.size()));
    return true;
}

bool zlib_decompress(const std::string& input, std::string& out,
                     std::string& error) {
    out.clear();
    error.clear();
    if (input.size() < 6) {
        error = "zlib stream is shorter than a header and trailer";
        return false;
    }
    const unsigned cmf = static_cast<unsigned char>(input[0]);
    const unsigned flag = static_cast<unsigned char>(input[1]);
    if ((cmf & 0x0f) != 8) {
        error = "zlib header does not select deflate";
        return false;
    }
    if ((cmf >> 4) > 7) {
        error = "zlib window is larger than 32k";
        return false;
    }
    if (((cmf << 8) | flag) % 31 != 0) {
        error = "zlib header check bits do not match";
        return false;
    }
    if ((flag & 0x20) != 0) {
        error = "zlib preset dictionaries are not supported";
        return false;
    }
    std::size_t end = 0;
    if (!inflate_stream(input, 2, end, out, error)) {
        out.clear();
        return false;
    }
    if (end != input.size() - 4) {
        out.clear();
        error = "zlib trailer is not directly after the deflate stream";
        return false;
    }
    std::uint32_t stored = 0;
    if (!read_u32_be(input, end, stored)) {
        out.clear();
        error = "truncated zlib trailer";
        return false;
    }
    if (stored != ::virex::adler32_of(out.data(), out.size())) {
        out.clear();
        error = "zlib adler32 does not match";
        return false;
    }
    return true;
}

bool gzip_compress(const std::string& input, int level, std::string& out,
                   std::string& error) {
    std::string body;
    if (!deflate(input, level, body, error)) {
        out.clear();
        return false;
    }
    out.clear();
    out.reserve(body.size() + 18);
    out.push_back(static_cast<char>(0x1f));
    out.push_back(static_cast<char>(0x8b));
    out.push_back(static_cast<char>(8));
    out.push_back(static_cast<char>(0));
    for (int i = 0; i < 4; ++i) {
        out.push_back(static_cast<char>(0));
    }
    out.push_back(static_cast<char>(level == 9 ? 2 : level == 1 ? 4 : 0));
    out.push_back(static_cast<char>(0xff));
    out += body;
    append_u32_le(out, ::virex::crc32_of(input.data(), input.size()));
    append_u32_le(out, static_cast<std::uint32_t>(input.size()));
    return true;
}

bool gzip_decompress(const std::string& input, std::string& out,
                     std::string& error) {
    out.clear();
    error.clear();
    if (input.empty()) {
        error = "gzip stream is empty";
        return false;
    }
    std::size_t pos = 0;
    while (pos < input.size()) {
        const std::size_t header_start = pos;
        if (input.size() - pos < 10) {
            out.clear();
            error = "truncated gzip header";
            return false;
        }
        const unsigned id1 = static_cast<unsigned char>(input[pos]);
        const unsigned id2 = static_cast<unsigned char>(input[pos + 1]);
        const unsigned method = static_cast<unsigned char>(input[pos + 2]);
        const unsigned flags = static_cast<unsigned char>(input[pos + 3]);
        if (id1 != 0x1f || id2 != 0x8b) {
            out.clear();
            error = "missing gzip magic";
            return false;
        }
        if (method != 8) {
            out.clear();
            error = "gzip method is not deflate";
            return false;
        }
        if ((flags & 0xe0) != 0) {
            out.clear();
            error = "gzip header uses reserved flags";
            return false;
        }
        pos += 10;
        if ((flags & 0x04) != 0) {
            std::uint32_t extra_len = 0;
            if (!read_u16_le(input, pos, extra_len)) {
                out.clear();
                error = "truncated gzip extra field";
                return false;
            }
            pos += 2;
            if (extra_len > input.size() - pos) {
                out.clear();
                error = "gzip extra field runs past the stream";
                return false;
            }
            pos += extra_len;
        }
        for (unsigned flag : {0x08u, 0x10u}) {
            if ((flags & flag) == 0) {
                continue;
            }
            const std::size_t stop = input.find('\0', pos);
            if (stop == std::string::npos) {
                out.clear();
                error = "unterminated gzip name or comment";
                return false;
            }
            pos = stop + 1;
        }
        if ((flags & 0x02) != 0) {
            std::uint32_t stored = 0;
            if (!read_u16_le(input, pos, stored)) {
                out.clear();
                error = "truncated gzip header crc";
                return false;
            }
            const std::uint32_t computed =
                ::virex::crc32_of(input.data() + header_start,
                                  pos - header_start) &
                0xffffu;
            if (computed != stored) {
                out.clear();
                error = "gzip header crc does not match";
                return false;
            }
            pos += 2;
        }

        const std::size_t member_start = out.size();
        std::size_t end = 0;
        if (!inflate_stream(input, pos, end, out, error)) {
            out.clear();
            return false;
        }
        const std::size_t member_size = out.size() - member_start;
        if (input.size() - end < 8) {
            out.clear();
            error = "truncated gzip trailer";
            return false;
        }
        std::uint32_t stored_crc = 0;
        std::uint32_t stored_size = 0;
        if (!read_u32_le(input, end, stored_crc) ||
            !read_u32_le(input, end + 4, stored_size)) {
            out.clear();
            error = "truncated gzip trailer";
            return false;
        }
        if (stored_crc !=
            ::virex::crc32_of(out.data() + member_start, member_size)) {
            out.clear();
            error = "gzip crc32 does not match";
            return false;
        }
        if (stored_size != static_cast<std::uint32_t>(member_size)) {
            out.clear();
            error = "gzip size does not match";
            return false;
        }
        pos = end + 8;
    }
    return true;
}

} // namespace compressx
} // namespace virex
