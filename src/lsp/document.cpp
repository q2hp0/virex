#include "lsp/document.h"

#include <algorithm>
#include <cstdint>

namespace virex {
namespace lsp {

namespace {

bool word_byte(unsigned char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c == '_';
}

// decodes one utf-8 sequence and reports its width plus the number of utf-16
// code units it occupies. malformed bytes count as one replacement character
// so a broken buffer still maps without looping forever.
std::size_t decode_utf8(const std::string& text, std::size_t at,
                        std::uint32_t& code, std::size_t& units) {
    const unsigned char first = static_cast<unsigned char>(text[at]);
    if (first < 0x80) {
        code = first;
        units = 1;
        return 1;
    }

    std::size_t width = 0;
    std::uint32_t value = 0;
    if ((first & 0xe0) == 0xc0) {
        width = 2;
        value = first & 0x1f;
    } else if ((first & 0xf0) == 0xe0) {
        width = 3;
        value = first & 0x0f;
    } else if ((first & 0xf8) == 0xf0) {
        width = 4;
        value = first & 0x07;
    } else {
        code = 0xfffd;
        units = 1;
        return 1;
    }

    if (at + width > text.size()) {
        code = 0xfffd;
        units = 1;
        return 1;
    }
    for (std::size_t i = 1; i < width; ++i) {
        const unsigned char next = static_cast<unsigned char>(text[at + i]);
        if ((next & 0xc0) != 0x80) {
            code = 0xfffd;
            units = 1;
            return 1;
        }
        value = (value << 6) | (next & 0x3f);
    }
    code = value;
    units = value > 0xffff ? 2 : 1;
    return width;
}

} // namespace

document::document(std::string uri, std::string text, long long version)
    : uri_(std::move(uri)), text_(std::move(text)), version_(version) {
    reindex();
}

void document::open(std::string uri, std::string text, long long version) {
    uri_ = std::move(uri);
    text_ = std::move(text);
    version_ = version;
    reindex();
}

void document::update_full(std::string text, long long version) {
    text_ = std::move(text);
    version_ = version;
    reindex();
}

void document::reindex() {
    line_starts_.clear();
    line_starts_.push_back(0);
    for (std::size_t i = 0; i < text_.size(); ++i) {
        if (text_[i] == '\n') {
            line_starts_.push_back(i + 1);
        }
    }
}

std::size_t document::line_start(std::size_t line) const {
    if (line >= line_starts_.size()) {
        return text_.size();
    }
    return line_starts_[line];
}

std::size_t document::line_end(std::size_t line) const {
    if (line >= line_starts_.size()) {
        return text_.size();
    }
    std::size_t end = line + 1 < line_starts_.size()
                          ? line_starts_[line + 1] - 1
                          : text_.size();
    if (end > line_starts_[line] && text_[end - 1] == '\r') {
        --end;
    }
    return end;
}

std::string document::line_text(std::size_t line) const {
    if (line >= line_starts_.size()) {
        return std::string();
    }
    const std::size_t begin = line_starts_[line];
    const std::size_t end = line_end(line);
    return text_.substr(begin, end - begin);
}

bool document::offset_at(const text_position& position,
                         std::size_t& out) const {
    if (position.line >= line_starts_.size()) {
        return false;
    }
    const std::size_t begin = line_starts_[position.line];
    const std::size_t end = line_end(position.line);
    std::size_t at = begin;
    std::size_t units = 0;
    while (at < end && units < position.character) {
        std::uint32_t code = 0;
        std::size_t width_units = 1;
        const std::size_t width = decode_utf8(text_, at, code, width_units);
        units += width_units;
        at += width;
    }
    out = at;
    return true;
}

text_position document::position_at(std::size_t offset) const {
    const std::size_t at = std::min(offset, text_.size());
    const auto it = std::upper_bound(line_starts_.begin(), line_starts_.end(),
                                     at);
    const std::size_t line =
        it == line_starts_.begin()
            ? 0
            : static_cast<std::size_t>(std::distance(line_starts_.begin(),
                                                     it) - 1);

    text_position position;
    position.line = line;
    std::size_t cursor = line_starts_[line];
    while (cursor < at) {
        std::uint32_t code = 0;
        std::size_t units = 1;
        const std::size_t width = decode_utf8(text_, cursor, code, units);
        position.character += units;
        cursor += width;
    }
    return position;
}

text_range document::range_of(std::size_t offset, std::size_t length) const {
    text_range range;
    range.start = position_at(offset);
    range.end = position_at(offset + length);
    return range;
}

bool document::word_at(std::size_t offset, std::size_t& begin,
                       std::size_t& length) const {
    if (text_.empty()) {
        return false;
    }
    std::size_t at = std::min(offset, text_.size());
    // a cursor sits between characters. prefer the word to its left when the
    // cursor itself is on whitespace, which matches hover after typing.
    if (at > 0 && (at == text_.size() || !word_byte(
                       static_cast<unsigned char>(text_[at])))) {
        if (word_byte(static_cast<unsigned char>(text_[at - 1]))) {
            --at;
        }
    }
    if (at >= text_.size() ||
        !word_byte(static_cast<unsigned char>(text_[at]))) {
        return false;
    }
    std::size_t start = at;
    while (start > 0 &&
           word_byte(static_cast<unsigned char>(text_[start - 1]))) {
        --start;
    }
    std::size_t end = at;
    while (end < text_.size() &&
           word_byte(static_cast<unsigned char>(text_[end]))) {
        ++end;
    }
    begin = start;
    length = end - start;
    return true;
}

} // namespace lsp
} // namespace virex
