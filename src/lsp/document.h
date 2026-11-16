#pragma once

#include "lsp/protocol.h"

#include <cstddef>
#include <string>
#include <vector>

namespace virex {
namespace lsp {

// an open editor buffer. the server keeps the text exactly as the client sent
// it and does the utf-16 conversion itself, because byte offsets and protocol
// offsets disagree as soon as a file contains anything outside ascii.
class document {
public:
    document() = default;
    document(std::string uri, std::string text, long long version = 0);

    const std::string& uri() const { return uri_; }
    const std::string& text() const { return text_; }
    long long version() const { return version_; }

    void open(std::string uri, std::string text, long long version);
    void update_full(std::string text, long long version);

    std::size_t line_count() const { return line_starts_.size(); }
    std::size_t line_start(std::size_t line) const;
    std::size_t line_end(std::size_t line) const;
    std::string line_text(std::size_t line) const;

    // false when the line does not exist. a character past the end of the
    // line is clamped to the line end, which is what editors do with a stale
    // column after an edit.
    bool offset_at(const text_position& position, std::size_t& out) const;
    text_position position_at(std::size_t offset) const;
    text_range range_of(std::size_t offset, std::size_t length) const;

    // identifier under a cursor. true when a word was found, with the byte
    // range of the whole word, not just the part from the cursor onwards.
    bool word_at(std::size_t offset, std::size_t& begin,
                 std::size_t& length) const;

private:
    void reindex();

    std::string uri_;
    std::string text_;
    long long version_ = 0;
    std::vector<std::size_t> line_starts_;
};

} // namespace lsp
} // namespace virex
