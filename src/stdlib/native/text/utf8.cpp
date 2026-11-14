#include "stdlib/native/text/utf8.h"

namespace virex {
namespace unicode {

namespace {

bool next_point(const std::string& text, std::size_t& at,
                std::uint32_t& point) {
    if (at >= text.size()) {
        return false;
    }
    const auto first = static_cast<unsigned char>(text[at]);
    int extra = 0;
    std::uint32_t value = 0;
    std::uint32_t minimum = 0;

    if (first < 0x80) {
        point = first;
        ++at;
        return true;
    }
    if ((first & 0xe0u) == 0xc0u) {
        extra = 1;
        value = first & 0x1fu;
        minimum = 0x80u;
    } else if ((first & 0xf0u) == 0xe0u) {
        extra = 2;
        value = first & 0x0fu;
        minimum = 0x800u;
    } else if ((first & 0xf8u) == 0xf0u) {
        extra = 3;
        value = first & 0x07u;
        minimum = 0x10000u;
    } else {
        return false;
    }

    if (at + static_cast<std::size_t>(extra) >= text.size()) {
        return false;
    }
    for (int i = 1; i <= extra; ++i) {
        const auto byte = static_cast<unsigned char>(text[at + static_cast<std::size_t>(i)]);
        if ((byte & 0xc0u) != 0x80u) {
            return false;
        }
        value = (value << 6) | (byte & 0x3fu);
    }
    if (value < minimum || value > 0x10ffffu ||
        (value >= 0xd800u && value <= 0xdfffu)) {
        return false;
    }
    point = value;
    at += static_cast<std::size_t>(extra) + 1;
    return true;
}

} // namespace

bool valid(const std::string& text) {
    std::size_t at = 0;
    while (at < text.size()) {
        std::uint32_t point = 0;
        if (!next_point(text, at, point)) {
            return false;
        }
    }
    return true;
}

bool count(const std::string& text, std::size_t& out) {
    std::size_t at = 0;
    std::size_t points = 0;
    while (at < text.size()) {
        std::uint32_t point = 0;
        if (!next_point(text, at, point)) {
            return false;
        }
        ++points;
    }
    out = points;
    return true;
}

bool decode(const std::string& text, std::vector<std::uint32_t>& out) {
    std::size_t at = 0;
    while (at < text.size()) {
        std::uint32_t point = 0;
        if (!next_point(text, at, point)) {
            return false;
        }
        out.push_back(point);
    }
    return true;
}

bool encode(const std::vector<std::uint32_t>& points, std::string& out) {
    out.clear();
    for (std::uint32_t point : points) {
        if (point > 0x10ffffu || (point >= 0xd800u && point <= 0xdfffu)) {
            return false;
        }
        if (point < 0x80u) {
            out.push_back(static_cast<char>(point));
        } else if (point < 0x800u) {
            out.push_back(static_cast<char>(0xc0u | (point >> 6)));
            out.push_back(static_cast<char>(0x80u | (point & 0x3fu)));
        } else if (point < 0x10000u) {
            out.push_back(static_cast<char>(0xe0u | (point >> 12)));
            out.push_back(static_cast<char>(0x80u | ((point >> 6) & 0x3fu)));
            out.push_back(static_cast<char>(0x80u | (point & 0x3fu)));
        } else {
            out.push_back(static_cast<char>(0xf0u | (point >> 18)));
            out.push_back(static_cast<char>(0x80u | ((point >> 12) & 0x3fu)));
            out.push_back(static_cast<char>(0x80u | ((point >> 6) & 0x3fu)));
            out.push_back(static_cast<char>(0x80u | (point & 0x3fu)));
        }
    }
    return true;
}

} // namespace unicode
} // namespace virex
