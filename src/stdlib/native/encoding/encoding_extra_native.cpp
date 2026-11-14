#include "stdlib/native/encoding/encoding_extra_native.h"

#include "stdlib/native/encoding/base_codecs.h"
#include "stdlib/native/native_util.h"

#include <cstdint>
#include <string>

namespace virex {

namespace {

using native::text;
using native::want_text;

value n_base32_encode(native_context& ctx, const value* args, std::size_t) {
    return text(ctx, encoding::base32_encode(
                         want_text(ctx, args[0], "base32_encode")));
}

value n_base32_decode(native_context& ctx, const value* args, std::size_t) {
    const std::string source = want_text(ctx, args[0], "base32_decode");
    std::string out;
    if (!encoding::base32_decode(source, out)) {
        throw vm_error("base32_decode: input is not valid base32", ctx.pc);
    }
    return text(ctx, out);
}

value n_base64url_encode(native_context& ctx, const value* args,
                         std::size_t) {
    return text(ctx, encoding::base64url_encode(
                         want_text(ctx, args[0], "base64url_encode")));
}

value n_base64url_decode(native_context& ctx, const value* args,
                         std::size_t) {
    const std::string source = want_text(ctx, args[0], "base64url_decode");
    std::string out;
    if (!encoding::base64url_decode(source, out)) {
        throw vm_error("base64url_decode: input is not valid base64url", ctx.pc);
    }
    return text(ctx, out);
}

value n_hexdump(native_context& ctx, const value* args, std::size_t) {
    const std::string bytes = want_text(ctx, args[0], "encoding_hexdump");
    static const char digits[] = "0123456789abcdef";
    std::string out;
    out.reserve((bytes.size() / 16 + 1) * 76);
    for (std::size_t base = 0; base < bytes.size(); base += 16) {
        char offset[9];
        const std::uint64_t at = static_cast<std::uint64_t>(base);
        for (int i = 7; i >= 0; --i) {
            offset[i] = digits[(at >> ((7 - i) * 4)) & 0x0fu];
        }
        out.append(offset, 8);
        out += "  ";
        const std::size_t take =
            bytes.size() - base < 16 ? bytes.size() - base : 16;
        for (std::size_t i = 0; i < 16; ++i) {
            if (i < take) {
                const auto b = static_cast<unsigned char>(bytes[base + i]);
                out.push_back(digits[b >> 4]);
                out.push_back(digits[b & 0x0fu]);
            } else {
                out += "  ";
            }
            if (i == 7) {
                out.push_back(' ');
            }
        }
        out += " |";
        for (std::size_t i = 0; i < take; ++i) {
            const auto b = static_cast<unsigned char>(bytes[base + i]);
            out.push_back(b >= 0x20u && b < 0x7fu ? static_cast<char>(b) : '.');
        }
        out += '|';
        if (base + take < bytes.size()) {
            out.push_back('\n');
        }
    }
    return text(ctx, out);
}

} // namespace

const native_entry encoding_extra_native_table[] = {
    {"base32_encode", 1, n_base32_encode},
    {"base32_decode", 1, n_base32_decode},
    {"base64url_encode", 1, n_base64url_encode},
    {"base64url_decode", 1, n_base64url_decode},
    {"encoding_hexdump", 1, n_hexdump},
};

const std::size_t encoding_extra_native_count =
    sizeof(encoding_extra_native_table) /
    sizeof(encoding_extra_native_table[0]);

} // namespace virex
