#include "stdlib/native/encoding/base_codecs.h"

#include <cstdint>

namespace virex {
namespace encoding {

namespace {

const char base32_alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567";

int base32_value(unsigned char c) {
    if (c >= 'A' && c <= 'Z') {
        return c - 'A';
    }
    if (c >= 'a' && c <= 'z') {
        return c - 'a';
    }
    if (c >= '2' && c <= '7') {
        return c - '2' + 26;
    }
    return -1;
}

int base64url_value(unsigned char c) {
    if (c >= 'A' && c <= 'Z') {
        return c - 'A';
    }
    if (c >= 'a' && c <= 'z') {
        return c - 'a' + 26;
    }
    if (c >= '0' && c <= '9') {
        return c - '0' + 52;
    }
    if (c == '-') {
        return 62;
    }
    if (c == '_') {
        return 63;
    }
    return -1;
}

bool is_space(unsigned char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

} // namespace

std::string base32_encode(const std::string& data) {
    std::string out;
    out.reserve(((data.size() + 4) / 5) * 8);
    std::size_t at = 0;
    while (at < data.size()) {
        const std::size_t take = data.size() - at < 5 ? data.size() - at : 5;
        unsigned char block[5] = {0, 0, 0, 0, 0};
        for (std::size_t i = 0; i < take; ++i) {
            block[i] = static_cast<unsigned char>(data[at + i]);
        }
        const std::uint64_t bits =
            (static_cast<std::uint64_t>(block[0]) << 32) |
            (static_cast<std::uint64_t>(block[1]) << 24) |
            (static_cast<std::uint64_t>(block[2]) << 16) |
            (static_cast<std::uint64_t>(block[3]) << 8) |
            static_cast<std::uint64_t>(block[4]);
        const std::size_t chars =
            (take * 8 + 4) / 5; // 1->2, 2->4, 3->5, 4->7, 5->8
        for (std::size_t i = 0; i < chars; ++i) {
            const int shift = static_cast<int>(35 - i * 5);
            out.push_back(base32_alphabet[(bits >> shift) & 0x1fu]);
        }
        at += take;
    }
    while (out.size() % 8 != 0) {
        out.push_back('=');
    }
    return out;
}

bool base32_decode(const std::string& text, std::string& out) {
    std::string clean;
    clean.reserve(text.size());
    for (char c : text) {
        if (!is_space(static_cast<unsigned char>(c))) {
            clean.push_back(c);
        }
    }

    std::size_t padding = 0;
    while (!clean.empty() && clean.back() == '=') {
        clean.pop_back();
        ++padding;
    }
    if (clean.empty()) {
        out.clear();
        return padding == 0 || padding <= 6;
    }
    if (clean.size() % 8 == 1 || clean.size() % 8 == 3 ||
        clean.size() % 8 == 6) {
        return false;
    }

    std::uint64_t buffer = 0;
    int bits = 0;
    out.clear();
    for (char c : clean) {
        const int digit = base32_value(static_cast<unsigned char>(c));
        if (digit < 0) {
            return false;
        }
        buffer = (buffer << 5) | static_cast<std::uint64_t>(digit);
        bits += 5;
        while (bits >= 8) {
            bits -= 8;
            out.push_back(static_cast<char>((buffer >> bits) & 0xffu));
        }
    }
    return true;
}

std::string base64url_encode(const std::string& data) {
    static const char alphabet[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    std::string out;
    out.reserve(((data.size() + 2) / 3) * 4);
    std::size_t at = 0;
    while (at + 2 < data.size()) {
        const auto a = static_cast<unsigned char>(data[at]);
        const auto b = static_cast<unsigned char>(data[at + 1]);
        const auto c = static_cast<unsigned char>(data[at + 2]);
        out.push_back(alphabet[a >> 2]);
        out.push_back(alphabet[((a & 0x03u) << 4) | (b >> 4)]);
        out.push_back(alphabet[((b & 0x0fu) << 2) | (c >> 6)]);
        out.push_back(alphabet[c & 0x3fu]);
        at += 3;
    }
    if (at < data.size()) {
        const auto a = static_cast<unsigned char>(data[at]);
        const auto b =
            at + 1 < data.size() ? static_cast<unsigned char>(data[at + 1]) : 0;
        out.push_back(alphabet[a >> 2]);
        out.push_back(alphabet[((a & 0x03u) << 4) | (b >> 4)]);
        if (at + 1 < data.size()) {
            out.push_back(alphabet[(b & 0x0fu) << 2]);
        }
    }
    return out;
}

bool base64url_decode(const std::string& text, std::string& out) {
    std::string clean;
    clean.reserve(text.size());
    for (char c : text) {
        if (!is_space(static_cast<unsigned char>(c))) {
            clean.push_back(c);
        }
    }
    while (!clean.empty() && clean.back() == '=') {
        clean.pop_back();
    }
    if (clean.size() % 4 == 1) {
        return false;
    }

    std::uint32_t buffer = 0;
    int bits = 0;
    out.clear();
    for (char c : clean) {
        const int digit = base64url_value(static_cast<unsigned char>(c));
        if (digit < 0) {
            return false;
        }
        buffer = (buffer << 6) | static_cast<std::uint32_t>(digit);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out.push_back(static_cast<char>((buffer >> bits) & 0xffu));
        }
    }
    return true;
}

} // namespace encoding
} // namespace virex
