#include "stdlib/native/encoding/encoding_native.h"

#include "common/error.h"
#include "gc/heap/heap.h"

#include <cstdint>
#include <string>

namespace virex {

namespace {

std::string want_text(native_context& ctx, value v, const char* what) {
    object_header* o = ctx.h.object_of(v);
    if (o == nullptr || o->kind != obj_kind::string) {
        throw vm_error(std::string(what) + " expects a string", ctx.pc);
    }
    return std::string(string_data(o), o->length);
}

value make_text(native_context& ctx, const std::string& text) {
    return make_obj(ctx.h.alloc_string(text.data(), text.size()));
}

const char base64_alphabet[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

int base64_value(unsigned char c) {
    if (c >= 'A' && c <= 'Z') {
        return c - 'A';
    }
    if (c >= 'a' && c <= 'z') {
        return c - 'a' + 26;
    }
    if (c >= '0' && c <= '9') {
        return c - '0' + 52;
    }
    if (c == '+') {
        return 62;
    }
    if (c == '/') {
        return 63;
    }
    return -1;
}

int hex_value(unsigned char c) {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

bool url_unreserved(unsigned char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
           (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' ||
           c == '~';
}

} // namespace

namespace {

value n_base64_encode(native_context& ctx, const value* args, std::size_t) {
    std::string text = want_text(ctx, args[0], "base64_encode");
    std::string out;
    out.reserve(((text.size() + 2) / 3) * 4);
    std::size_t i = 0;
    while (i + 2 < text.size()) {
        const unsigned char a = static_cast<unsigned char>(text[i]);
        const unsigned char b = static_cast<unsigned char>(text[i + 1]);
        const unsigned char c = static_cast<unsigned char>(text[i + 2]);
        out.push_back(base64_alphabet[a >> 2]);
        out.push_back(base64_alphabet[((a & 0x03) << 4) | (b >> 4)]);
        out.push_back(base64_alphabet[((b & 0x0f) << 2) | (c >> 6)]);
        out.push_back(base64_alphabet[c & 0x3f]);
        i += 3;
    }
    if (i < text.size()) {
        const unsigned char a = static_cast<unsigned char>(text[i]);
        const unsigned char b =
            i + 1 < text.size() ? static_cast<unsigned char>(text[i + 1]) : 0;
        out.push_back(base64_alphabet[a >> 2]);
        out.push_back(base64_alphabet[((a & 0x03) << 4) | (b >> 4)]);
        if (i + 1 < text.size()) {
            out.push_back(base64_alphabet[(b & 0x0f) << 2]);
            out.push_back('=');
        } else {
            out.push_back('=');
            out.push_back('=');
        }
    }
    return make_text(ctx, out);
}

value n_base64_decode(native_context& ctx, const value* args, std::size_t) {
    std::string text = want_text(ctx, args[0], "base64_decode");
    std::string clean;
    clean.reserve(text.size());
    for (char c : text) {
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            continue;
        }
        clean.push_back(c);
    }

    if (clean.size() % 4 == 1) {
        throw vm_error("base64_decode: truncated input", ctx.pc);
    }
    while (clean.size() % 4 != 0) {
        clean.push_back('=');
    }

    std::string out;
    out.reserve((clean.size() / 4) * 3);
    for (std::size_t i = 0; i < clean.size(); i += 4) {
        int values[4] = {0, 0, 0, 0};
        int padding = 0;
        for (int j = 0; j < 4; ++j) {
            const unsigned char c = static_cast<unsigned char>(clean[i + j]);
            if (c == '=') {
                // padding is only legal at the tail of the last group
                if (j < 2 || i + 4 != clean.size()) {
                    throw vm_error("base64_decode: misplaced padding", ctx.pc);
                }
                ++padding;
                values[j] = 0;
                continue;
            }
            if (padding != 0) {
                throw vm_error("base64_decode: data after padding", ctx.pc);
            }
            int v = base64_value(c);
            if (v < 0) {
                throw vm_error("base64_decode: invalid character", ctx.pc);
            }
            values[j] = v;
        }
        out.push_back(static_cast<char>((values[0] << 2) | (values[1] >> 4)));
        if (padding < 2) {
            out.push_back(
                static_cast<char>(((values[1] & 0x0f) << 4) | (values[2] >> 2)));
        }
        if (padding < 1) {
            out.push_back(
                static_cast<char>(((values[2] & 0x03) << 6) | values[3]));
        }
    }
    return make_text(ctx, out);
}

value n_hex_encode(native_context& ctx, const value* args, std::size_t) {
    std::string text = want_text(ctx, args[0], "hex_encode");
    static const char digits[] = "0123456789abcdef";
    std::string out;
    out.reserve(text.size() * 2);
    for (char c : text) {
        const unsigned char b = static_cast<unsigned char>(c);
        out.push_back(digits[b >> 4]);
        out.push_back(digits[b & 0x0f]);
    }
    return make_text(ctx, out);
}

value n_hex_decode(native_context& ctx, const value* args, std::size_t) {
    std::string text = want_text(ctx, args[0], "hex_decode");
    if (text.size() % 2 != 0) {
        throw vm_error("hex_decode: odd number of digits", ctx.pc);
    }
    std::string out;
    out.reserve(text.size() / 2);
    for (std::size_t i = 0; i < text.size(); i += 2) {
        const int high = hex_value(static_cast<unsigned char>(text[i]));
        const int low = hex_value(static_cast<unsigned char>(text[i + 1]));
        if (high < 0 || low < 0) {
            throw vm_error("hex_decode: invalid digit", ctx.pc);
        }
        out.push_back(static_cast<char>((high << 4) | low));
    }
    return make_text(ctx, out);
}

value n_url_encode(native_context& ctx, const value* args, std::size_t) {
    std::string text = want_text(ctx, args[0], "url_encode");
    static const char digits[] = "0123456789ABCDEF";
    std::string out;
    out.reserve(text.size() * 3);
    for (char c : text) {
        const unsigned char b = static_cast<unsigned char>(c);
        if (url_unreserved(b)) {
            out.push_back(static_cast<char>(b));
            continue;
        }
        out.push_back('%');
        out.push_back(digits[b >> 4]);
        out.push_back(digits[b & 0x0f]);
    }
    return make_text(ctx, out);
}

value n_url_decode(native_context& ctx, const value* args, std::size_t) {
    std::string text = want_text(ctx, args[0], "url_decode");
    std::string out;
    out.reserve(text.size());
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (c == '+') {
            out.push_back(' ');
            continue;
        }
        if (c != '%') {
            out.push_back(c);
            continue;
        }
        if (i + 2 >= text.size()) {
            throw vm_error("url_decode: truncated escape", ctx.pc);
        }
        const int high = hex_value(static_cast<unsigned char>(text[i + 1]));
        const int low = hex_value(static_cast<unsigned char>(text[i + 2]));
        if (high < 0 || low < 0) {
            throw vm_error("url_decode: invalid escape", ctx.pc);
        }
        out.push_back(static_cast<char>((high << 4) | low));
        i += 2;
    }
    return make_text(ctx, out);
}

} // namespace

const native_entry encoding_native_table[] = {
    {"base64_encode", 1, n_base64_encode},
    {"base64_decode", 1, n_base64_decode},
    {"hex_encode", 1, n_hex_encode},
    {"hex_decode", 1, n_hex_decode},
    {"url_encode", 1, n_url_encode},
    {"url_decode", 1, n_url_decode},
};

const std::size_t encoding_native_count =
    sizeof(encoding_native_table) / sizeof(encoding_native_table[0]);

} // namespace virex
