#include "test_harness.h"

#include "common/checksum.h"
#include "stdlib/native/compress/compress.h"
#include "stdlib/native/eval.h"

#include <cstdint>
#include <string>
#include <vector>

namespace {

using virex::compressx::deflate;
using virex::compressx::gzip_compress;
using virex::compressx::gzip_decompress;
using virex::compressx::inflate;
using virex::compressx::zlib_compress;
using virex::compressx::zlib_decompress;

std::string hex_decode(const char* hex) {
    std::string out;
    int value = 0;
    int digits = 0;
    for (const char* p = hex; *p != '\0'; ++p) {
        const char c = *p;
        int nibble = 0;
        if (c >= '0' && c <= '9') {
            nibble = c - '0';
        } else if (c >= 'a' && c <= 'f') {
            nibble = c - 'a' + 10;
        } else {
            continue;
        }
        value = (value << 4) | nibble;
        if (++digits == 2) {
            out.push_back(static_cast<char>(value));
            value = 0;
            digits = 0;
        }
    }
    return out;
}

std::string script(const std::string& body) {
    return "fn main() {\n" + body + "}\n";
}

std::string byte_range() {
    std::string out;
    for (int i = 0; i < 256; ++i) {
        out.push_back(static_cast<char>(i));
    }
    return out;
}

// a stored deflate block is a byte aligned length, its inverse and the bytes,
// so test fixtures can build a stream without borrowing the writer.
std::string stored_block(const std::string& payload) {
    std::string out;
    out.push_back(static_cast<char>(0x01));
    const std::uint32_t length =
        static_cast<std::uint32_t>(payload.size());
    out.push_back(static_cast<char>(length & 0xff));
    out.push_back(static_cast<char>((length >> 8) & 0xff));
    const std::uint32_t inverse = ~length;
    out.push_back(static_cast<char>(inverse & 0xff));
    out.push_back(static_cast<char>((inverse >> 8) & 0xff));
    out += payload;
    return out;
}

void append_u32_le(std::string& out, std::uint32_t value) {
    for (int i = 0; i < 4; ++i) {
        out.push_back(static_cast<char>((value >> (8 * i)) & 0xff));
    }
}

void append_u16_le(std::string& out, std::uint32_t value) {
    out.push_back(static_cast<char>(value & 0xff));
    out.push_back(static_cast<char>((value >> 8) & 0xff));
}

// builds one gzip member by hand. the body is a stored block so a header bug
// cannot hide behind a matching writer bug.
std::string gzip_member(const std::string& payload, unsigned flags = 0,
                        const std::string& extra = std::string(),
                        const std::string& name = std::string(),
                        const std::string& comment = std::string(),
                        bool bad_header_crc = false) {
    std::string out;
    out.push_back(static_cast<char>(0x1f));
    out.push_back(static_cast<char>(0x8b));
    out.push_back(static_cast<char>(8));
    out.push_back(static_cast<char>(flags));
    for (int i = 0; i < 4; ++i) {
        out.push_back(static_cast<char>(0));
    }
    out.push_back(static_cast<char>(0));
    out.push_back(static_cast<char>(0xff));
    if ((flags & 0x04) != 0) {
        append_u16_le(out, static_cast<std::uint32_t>(extra.size()));
        out += extra;
    }
    if ((flags & 0x08) != 0) {
        out += name;
        out.push_back('\0');
    }
    if ((flags & 0x10) != 0) {
        out += comment;
        out.push_back('\0');
    }
    if ((flags & 0x02) != 0) {
        std::uint32_t crc = virex::crc32_of(out.data(), out.size()) & 0xffffu;
        if (bad_header_crc) {
            crc ^= 1u;
        }
        append_u16_le(out, crc);
    }
    out += stored_block(payload);
    append_u32_le(out, virex::crc32_of(payload.data(), payload.size()));
    append_u32_le(out, static_cast<std::uint32_t>(payload.size()));
    return out;
}

std::string zlib_stream(const std::string& payload, unsigned char cmf,
                        unsigned char flag) {
    std::string out;
    out.push_back(static_cast<char>(cmf));
    out.push_back(static_cast<char>(flag));
    out += stored_block(payload);
    const std::uint32_t adler =
        virex::adler32_of(payload.data(), payload.size());
    for (int i = 3; i >= 0; --i) {
        out.push_back(static_cast<char>((adler >> (8 * i)) & 0xff));
    }
    return out;
}

bool inflate_fails(const std::string& data) {
    std::string out;
    std::string error;
    return !inflate(data, out, error);
}

bool unzlib_fails(const std::string& data) {
    std::string out;
    std::string error;
    return !zlib_decompress(data, out, error);
}

bool ungzip_fails(const std::string& data) {
    std::string out;
    std::string error;
    return !gzip_decompress(data, out, error);
}

std::string pseudo_random(std::size_t size) {
    std::string out;
    out.reserve(size);
    std::uint32_t state = 0x12345678u;
    for (std::size_t i = 0; i < size; ++i) {
        state = state * 1664525u + 1013904223u;
        out.push_back(static_cast<char>((state >> 24) & 0xff));
    }
    return out;
}

// every level, container and payload shape has to survive a round trip.
void check_round_trips() {
    std::vector<std::string> payloads;
    payloads.push_back(std::string());
    payloads.push_back("x");
    payloads.push_back("hello");
    payloads.push_back("abcabcabcabcabcabcabc");
    payloads.push_back(std::string(1000, 'a'));
    payloads.push_back(byte_range());
    payloads.push_back(pseudo_random(8192));
    payloads.push_back(std::string(70000, 'z'));
    const std::string far = pseudo_random(30000);
    payloads.push_back(far + far);
    std::string mixed;
    for (int i = 0; i < 40; ++i) {
        mixed += "the quick brown fox jumps over the lazy dog. ";
    }
    payloads.push_back(mixed);

    for (const std::string& payload : payloads) {
        for (int level = 0; level <= 9; ++level) {
            std::string body;
            std::string error;
            require(deflate(payload, level, body, error),
                    "deflate succeeds at every level");
            std::string back;
            require(inflate(body, back, error), "a deflate result inflates");
            require(back == payload, "a deflate round trip keeps the bytes");

            std::string wrapped;
            require(zlib_compress(payload, level, wrapped, error),
                    "zlib compression succeeds");
            require(zlib_decompress(wrapped, back, error),
                    "a zlib result decompresses");
            require(back == payload, "a zlib round trip keeps the bytes");

            require(gzip_compress(payload, level, wrapped, error),
                    "gzip compression succeeds");
            require(gzip_decompress(wrapped, back, error),
                    "a gzip result decompresses");
            require(back == payload, "a gzip round trip keeps the bytes");
        }
    }
}

// a truncated stream must never be accepted, at any cut point.
void check_truncation() {
    std::string body;
    std::string error;
    require(deflate(pseudo_random(4000), 9, body, error),
            "the truncation fixture compresses");
    require(body.size() > 16, "the fixture is long enough to cut");
    for (std::size_t size = 0; size < body.size(); ++size) {
        const std::string cut = body.substr(0, size);
        std::string out;
        if (inflate(cut, out, error)) {
            require(false, "a truncated deflate stream is rejected at " +
                               std::to_string(size));
        }
    }

    std::string z;
    require(zlib_compress("truncate me at every point", 9, z, error),
            "the zlib fixture compresses");
    for (std::size_t size = 0; size < z.size(); ++size) {
        std::string out;
        if (zlib_decompress(z.substr(0, size), out, error)) {
            require(false, "a truncated zlib stream is rejected at " +
                               std::to_string(size));
        }
    }

    std::string g;
    require(gzip_compress("truncate me at every point", 9, g, error),
            "the gzip fixture compresses");
    for (std::size_t size = 0; size < g.size(); ++size) {
        std::string out;
        if (gzip_decompress(g.substr(0, size), out, error)) {
            require(false, "a truncated gzip stream is rejected at " +
                               std::to_string(size));
        }
    }
}

// bytes that a different implementation produced, so the reader is not only
// checked against its own writer.
void check_known_vectors() {
    const std::string hello_fixed = hex_decode("cb48cdc9c90700");
    std::string out;
    std::string error;
    require(inflate(hello_fixed, out, error), "a fixed block vector inflates");
    require_str(out, "hello", "the fixed block vector holds hello");

    const std::string empty_fixed = hex_decode("0300");
    require(inflate(empty_fixed, out, error), "an empty fixed block inflates");
    require_str(out, "", "an empty fixed block is empty");

    const std::string stored = hex_decode("010001fffe000102030405060708090a0b"
                                          "0c0d0e0f101112131415161718191a1b1c"
                                          "1d1e1f202122232425262728292a2b2c"
                                          "2d2e2f303132333435363738393a3b3c"
                                          "3d3e3f404142434445464748494a4b4c"
                                          "4d4e4f505152535455565758595a5b5c"
                                          "5d5e5f606162636465666768696a6b6c"
                                          "6d6e6f707172737475767778797a7b7c"
                                          "7d7e7f808182838485868788898a8b8c"
                                          "8d8e8f909192939495969798999a9b9c"
                                          "9d9e9fa0a1a2a3a4a5a6a7a8a9aaabac"
                                          "adaeafb0b1b2b3b4b5b6b7b8b9babbbc"
                                          "bdbebfc0c1c2c3c4c5c6c7c8c9cacbcc"
                                          "cdcecfd0d1d2d3d4d5d6d7d8d9dadbdcdd"
                                          "dedfe0e1e2e3e4e5e6e7e8e9eaebecedee"
                                          "eff0f1f2f3f4f5f6f7f8f9fafbfcfdfeff");
    require(inflate(stored, out, error), "a stored block vector inflates");
    require(out == byte_range(), "the stored block vector holds every byte");

    const std::string dynamic = hex_decode(
        "dd8cc109c0300cc456b9d514129a50bb3134fd74fac66bf4212138382c3a2a6da1"
        "0377549bed6e710f9b97de1c92d5d3636e9d4420c34b45fe88bf5c7c");
    require(inflate(dynamic, out, error), "a dynamic block vector inflates");
    std::string words;
    for (int i = 0; i < 4; ++i) {
        words += "alpha beta gamma delta epsilon zeta eta theta iota kappa "
                 "lambda mu ";
    }
    require_str(out, words, "the dynamic block vector holds its text");

    require(zlib_decompress(hex_decode("789ccb48cdc9c90700062c0215"), out,
                            error),
            "a zlib hello vector decompresses");
    require_str(out, "hello", "the zlib vector holds hello");
    require(zlib_decompress(hex_decode("789c030000000001"), out, error),
            "an empty zlib vector decompresses");
    require_str(out, "", "the empty zlib vector is empty");
}

// the writer has exact answers for tiny inputs, which pins block framing, the
// zlib header and trailer, and the gzip member layout.
void check_exact_output() {
    std::string out;
    std::string error;
    require(deflate("", 6, out, error), "deflate of nothing succeeds");
    require_str(out, hex_decode("0300"), "an empty deflate stream is two bytes");

    require(deflate("hello", 0, out, error), "stored deflate succeeds");
    require_str(out, hex_decode("010500faff68656c6c6f"),
                "level zero writes a stored block");

    require(zlib_compress("", 6, out, error), "zlib of nothing succeeds");
    require_str(out, hex_decode("789c030000000001"),
                "an empty zlib stream has a header and an adler32");

    require(gzip_compress("", 6, out, error), "gzip of nothing succeeds");
    require_str(out,
                hex_decode("1f8b08000000000000ff03000000000000000000"),
                "an empty gzip member is ten header bytes plus a trailer");

    require(gzip_compress("hello", 6, out, error), "gzip of hello succeeds");
    require_str(out,
                hex_decode("1f8b08000000000000ffcb48cdc9c9070086a6103605000000"),
                "a gzip member ends with crc32 and isize");

    // the optional level defaults to six
    std::string six;
    std::string defaulted;
    require(deflate("a level question", 6, six, error), "level six compresses");
    require(deflate("a level question", -1, defaulted, error) == false,
            "a negative level is refused");
    require(zlib_compress("a level question", 10, defaulted, error) == false,
            "a level above nine is refused");
    require(gzip_compress("a level question", -3, defaulted, error) == false,
            "gzip refuses a negative level");
}

void check_gzip_headers() {
    std::string out;
    std::string error;

    require(gzip_decompress(gzip_member("plain"), out, error),
            "a plain gzip member decompresses");
    require_str(out, "plain", "the plain member holds its bytes");

    require(gzip_decompress(gzip_member("extra", 0x04, "AB\x02\x00hi"), out,
                            error),
            "a gzip extra field is skipped");
    require_str(out, "extra", "the member with an extra field holds its bytes");

    require(gzip_decompress(gzip_member("named", 0x08, "", "file.txt"), out,
                            error),
            "a gzip stored name is skipped");
    require_str(out, "named", "the named member holds its bytes");

    require(gzip_decompress(gzip_member("noted", 0x10, "", "", "a note"), out,
                            error),
            "a gzip comment is skipped");
    require_str(out, "noted", "the member with a comment holds its bytes");

    require(gzip_decompress(gzip_member("checked", 0x02, "", "", "", false),
                            out, error),
            "a gzip header crc is verified");
    require_str(out, "checked", "the member with a header crc holds its bytes");

    // all optional fields at once, in the order the format requires
    const std::string all =
        gzip_member("all fields", 0x1e, "XY", "name.txt", "comment", false);
    require(gzip_decompress(all, out, error),
            "every optional header field is read");
    require_str(out, "all fields", "the full header member holds its bytes");

    const std::string multi =
        gzip_member("one ") + gzip_member("two") + gzip_member("");
    require(gzip_decompress(multi, out, error),
            "a multi member gzip stream decompresses");
    require_str(out, "one two", "the members are joined in order");

    require(ungzip_fails(gzip_member("bad", 0x02, "", "", "", true)),
            "a wrong gzip header crc is refused");
    require(ungzip_fails(gzip_member("bad", 0x20)),
            "reserved gzip flags are refused");
    require(ungzip_fails(gzip_member("bad") + "junk"),
            "trailing bytes after a gzip member are refused");
    require(ungzip_fails(gzip_member("one") + gzip_member("two") + "x"),
            "trailing bytes after the last member are refused");
    std::string bad_extra = gzip_member("bad", 0x04, "AB");
    bad_extra[10] = static_cast<char>(0xff);
    bad_extra[11] = static_cast<char>(0xff);
    require(ungzip_fails(bad_extra),
            "a declared extra field past the stream is refused");

    std::string unterminated = hex_decode("1f8b08080000000000ff");
    unterminated += "name-without-a-null";
    require(ungzip_fails(unterminated),
            "an unterminated gzip name is refused");

    std::string no_header_crc = gzip_member("bad", 0x02);
    no_header_crc.erase(10);
    require(ungzip_fails(no_header_crc),
            "a header crc flag without a crc is refused");

    std::string wrong_magic = gzip_member("bad");
    wrong_magic[0] = 'X';
    require(ungzip_fails(wrong_magic), "a wrong gzip magic is refused");

    std::string wrong_method = gzip_member("bad");
    wrong_method[2] = 7;
    require(ungzip_fails(wrong_method), "a gzip method other than deflate is refused");

    std::string wrong_crc = gzip_member("bad");
    wrong_crc[wrong_crc.size() - 8] ^= 1;
    require(ungzip_fails(wrong_crc), "a wrong gzip crc32 is refused");

    std::string wrong_size = gzip_member("bad");
    wrong_size[wrong_size.size() - 4] ^= 1;
    require(ungzip_fails(wrong_size), "a wrong gzip isize is refused");

    require(ungzip_fails(std::string()), "an empty gzip stream is refused");
    require(ungzip_fails(std::string(9, '\0')), "a short gzip header is refused");
}

void check_zlib_headers() {
    std::string out;
    std::string error;

    require(zlib_decompress(zlib_stream("body", 0x78, 0x9c), out, error),
            "a zlib stream built by hand decompresses");
    require_str(out, "body", "the zlib body is right");

    // a stream with the smallest window is still accepted
    require(zlib_decompress(zlib_stream("tiny", 0x08, 0x1d), out, error),
            "a small zlib window is accepted");
    require_str(out, "tiny", "the small window stream holds its bytes");

    std::string bad = zlib_stream("body", 0x78, 0x9c);
    bad[0] = static_cast<char>(0x79);
    require(unzlib_fails(bad), "a zlib method other than deflate is refused");

    bad = zlib_stream("body", 0x78, 0x9c);
    bad[0] = static_cast<char>(0x88);
    require(unzlib_fails(bad), "a zlib window above 32k is refused");

    bad = zlib_stream("body", 0x78, 0x9c);
    bad[1] = static_cast<char>(bad[1] ^ 1);
    require(unzlib_fails(bad), "wrong zlib check bits are refused");

    bad = zlib_stream("body", 0x78, 0x9c);
    bad[1] = static_cast<char>(bad[1] | 0x20);
    require(unzlib_fails(bad), "a zlib preset dictionary is refused");

    bad = zlib_stream("body", 0x78, 0x9c);
    bad[bad.size() - 1] ^= 1;
    require(unzlib_fails(bad), "a wrong zlib adler32 is refused");

    bad = zlib_stream("body", 0x78, 0x9c) + "x";
    require(unzlib_fails(bad), "trailing bytes after a zlib stream are refused");

    require(unzlib_fails(""), "an empty zlib stream is refused");
    require(unzlib_fails("abc"), "a zlib stream shorter than six bytes is refused");
}

void check_deflate_errors() {
    require(inflate_fails(std::string()), "an empty deflate stream is refused");
    require(inflate_fails("junk"), "random deflate bytes are refused");
    require(inflate_fails(hex_decode("0700")), "block type three is refused");
    require(inflate_fails(hex_decode("010500000068656c6c6f")),
            "a stored block whose inverse length is wrong is refused");
    require(inflate_fails(hex_decode("010500faff68656c")),
            "a stored block cut inside its data is refused");
    require(inflate_fails(hex_decode("4b046200")),
            "a match that reaches before the stream is refused");

    std::string body;
    std::string error;
    require(deflate("hello", 9, body, error), "the fixture compresses");
    require(inflate_fails(body + "x"), "trailing data after deflate is refused");
}

void run_core_tests() {
    check_exact_output();
    check_known_vectors();
    check_round_trips();
    check_gzip_headers();
    check_zlib_headers();
    check_deflate_errors();
    check_truncation();
}

void run_native_tests() {
    const std::string body =
        "  let text = \"compress me \";\n"
        "  for i in range(0, 8) { text += text; }\n"
        "  let d = compress_deflate(text);\n"
        "  let z = zlib_compress(text);\n"
        "  let g = gzip_compress(text);\n"
        "  println(len(compress_inflate(d)) == len(text));\n"
        "  println(zlib_decompress(z) == text);\n"
        "  println(gzip_decompress(g) == text);\n"
        "  println(compress_deflate(text) == compress_deflate(text, 6));\n"
        "  println(zlib_compress(text) == zlib_compress(text, 6));\n"
        "  println(gzip_compress(text) == gzip_compress(text, 6));\n"
        "  println(len(compress_deflate(text, 0)) > len(text));\n"
        "  println(len(compress_deflate(text, 9)) < len(text));\n"
        "  println(compress_inflate(compress_deflate(\"\")) == \"\");\n"
        "  println(zlib_decompress(zlib_compress(\"\")) == \"\");\n"
        "  println(gzip_decompress(gzip_compress(\"\")) == \"\");\n"
        "  let blob = \"\";\n"
        "  for b in range(0, 256) { blob += chr(b); }\n"
        "  println(compress_inflate(compress_deflate(blob, 9)) == blob);\n"
        "  println(zlib_decompress(zlib_compress(blob, 9)) == blob);\n"
        "  println(gzip_decompress(gzip_compress(blob, 9)) == blob);\n"
        "  let run = \"\";\n"
        "  for i in range(0, 3000) { run += \"ab\"; }\n"
        "  println(compress_inflate(compress_deflate(run, 9)) == run);\n";

    require_str(native_test::eval_output(script(body)),
                "1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n1\n",
                "the compression natives round trip text, binary and runs");

    // the optional level is part of the native arity, so calls with one and
    // two arguments reach the same function
    require_eq(native_test::eval_int(script(
                   "  let a = compress_deflate(\"abc\", 1);\n"
                   "  let b = compress_deflate(\"abc\", 9);\n"
                   "  return len(a) + len(b) + len(zlib_compress(\"abc\")) + "
                   "len(gzip_compress(\"abc\"));\n")),
               5 + 5 + 11 + 23,
               "small payloads compress to their documented lengths");

    require(native_test::run_fails(script("  return compress_deflate(1);\n")),
            "compress_deflate expects text");
    require(native_test::run_fails(script(
                "  return compress_deflate(\"x\", \"9\");\n")),
            "the level must be an int");
    require(native_test::run_fails(script(
                "  return compress_deflate(\"x\", 10);\n")),
            "the level is capped at nine");
    require(native_test::run_fails(script(
                "  return zlib_compress(\"x\", -1);\n")),
            "a negative level is refused");
    require(native_test::run_fails(script(
                "  return gzip_compress(\"x\", 99);\n")),
            "gzip refuses a level above nine");
    require(native_test::run_fails(script("  return compress_inflate(1);\n")),
            "compress_inflate expects text");
    require(native_test::run_fails(script("  return zlib_decompress(1);\n")),
            "zlib_decompress expects text");
    require(native_test::run_fails(script("  return gzip_decompress(1);\n")),
            "gzip_decompress expects text");
    require(native_test::run_fails(script("  return compress_inflate(\"junk\");\n")),
            "a bad deflate stream raises");
    require(native_test::run_fails(script("  return zlib_decompress(\"junk\");\n")),
            "a bad zlib stream raises");
    require(native_test::run_fails(script("  return gzip_decompress(\"junk\");\n")),
            "a bad gzip stream raises");
    require(native_test::run_fails(script(
                "  return zlib_decompress(zlib_compress(\"abc\") + \"x\");\n")),
            "trailing zlib bytes raise");
    require(native_test::run_fails(script(
                "  return gzip_decompress(gzip_compress(\"abc\") + \"x\");\n")),
            "trailing gzip bytes raise");
}

} // namespace

void test_native_compress() {
    run_core_tests();
    run_native_tests();
}
