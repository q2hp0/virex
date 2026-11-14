#include "stdlib/native/encoding/base85.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>

namespace virex {
namespace encoding {

namespace {

bool is_space(unsigned char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' ||
           c == '\v';
}

} // namespace

std::string base85_encode(const std::string& data) {
    std::string out;
    out.reserve((data.size() / 4 + 1) * 5);
    for (std::size_t at = 0; at < data.size(); at += 4) {
        const std::size_t take =
            data.size() - at < 4 ? data.size() - at : 4;
        std::uint32_t word = 0;
        for (std::size_t i = 0; i < 4; ++i) {
            word = (word << 8) |
                   (i < take ? static_cast<unsigned char>(data[at + i]) : 0u);
        }
        if (take == 4 && word == 0) {
            out.push_back('z');
            continue;
        }
        char digits[5];
        std::uint32_t rest = word;
        for (int i = 4; i >= 0; --i) {
            digits[i] = static_cast<char>('!' + rest % 85);
            rest /= 85;
        }
        out.append(digits, take + 1);
    }
    return out;
}

bool base85_decode(const std::string& text, std::string& out) {
    std::string decoded;
    decoded.reserve(text.size());
    std::uint32_t word = 0;
    int count = 0;
    for (char c : text) {
        const unsigned char b = static_cast<unsigned char>(c);
        if (b == '~') {
            break;
        }
        if (is_space(b)) {
            continue;
        }
        if (b == 'z') {
            if (count != 0) {
                return false;
            }
            decoded.append(4, '\0');
            continue;
        }
        if (b < '!' || b > 'u') {
            return false;
        }
        const std::uint64_t next =
            static_cast<std::uint64_t>(word) * 85 + (b - '!');
        if (next > 0xffffffffull) {
            return false;
        }
        word = static_cast<std::uint32_t>(next);
        ++count;
        if (count == 5) {
            decoded.push_back(static_cast<char>((word >> 24) & 0xffu));
            decoded.push_back(static_cast<char>((word >> 16) & 0xffu));
            decoded.push_back(static_cast<char>((word >> 8) & 0xffu));
            decoded.push_back(static_cast<char>(word & 0xffu));
            word = 0;
            count = 0;
        }
    }
    if (count == 1) {
        return false;
    }
    if (count > 1) {
        // a short group is padded with the highest digit, which leaves the
        // missing bytes zero instead of shifting the ones that were written
        for (int i = count; i < 5; ++i) {
            const std::uint64_t next =
                static_cast<std::uint64_t>(word) * 85 + 84;
            if (next > 0xffffffffull) {
                return false;
            }
            word = static_cast<std::uint32_t>(next);
        }
        for (int i = 0; i < count - 1; ++i) {
            decoded.push_back(
                static_cast<char>((word >> (24 - i * 8)) & 0xffu));
        }
    }
    out = std::move(decoded);
    return true;
}

bool z85_encode(const std::string& data, std::string& out) {
    static const char alphabet[] =
        "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"
        ".-:+=^!/*?&<>()[]{}@%$#";
    if (data.size() % 4 != 0) {
        return false;
    }
    std::string encoded;
    encoded.reserve(data.size() / 4 * 5);
    for (std::size_t at = 0; at < data.size(); at += 4) {
        std::uint32_t word =
            (static_cast<std::uint32_t>(static_cast<unsigned char>(data[at]))
             << 24) |
            (static_cast<std::uint32_t>(
                 static_cast<unsigned char>(data[at + 1]))
             << 16) |
            (static_cast<std::uint32_t>(
                 static_cast<unsigned char>(data[at + 2]))
             << 8) |
            static_cast<std::uint32_t>(static_cast<unsigned char>(data[at + 3]));
        char digits[5];
        for (int i = 4; i >= 0; --i) {
            digits[i] = alphabet[word % 85];
            word /= 85;
        }
        encoded.append(digits, 5);
    }
    out = std::move(encoded);
    return true;
}

bool z85_decode(const std::string& text, std::string& out) {
    static const char alphabet[] =
        "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"
        ".-:+=^!/*?&<>()[]{}@%$#";
    if (text.size() % 5 != 0) {
        return false;
    }
    int index[256];
    for (int& slot : index) {
        slot = -1;
    }
    for (int i = 0; i < 85; ++i) {
        index[static_cast<unsigned char>(alphabet[i])] = i;
    }
    std::string decoded;
    decoded.reserve(text.size() / 5 * 4);
    for (std::size_t at = 0; at < text.size(); at += 5) {
        std::uint64_t word = 0;
        for (std::size_t i = 0; i < 5; ++i) {
            const int digit =
                index[static_cast<unsigned char>(text[at + i])];
            if (digit < 0) {
                return false;
            }
            word = word * 85 + static_cast<std::uint64_t>(digit);
        }
        if (word > 0xffffffffull) {
            return false;
        }
        decoded.push_back(static_cast<char>((word >> 24) & 0xffu));
        decoded.push_back(static_cast<char>((word >> 16) & 0xffu));
        decoded.push_back(static_cast<char>((word >> 8) & 0xffu));
        decoded.push_back(static_cast<char>(word & 0xffu));
    }
    out = std::move(decoded);
    return true;
}

} // namespace encoding
} // namespace virex
