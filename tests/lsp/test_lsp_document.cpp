#include "test_harness.h"

#include "lsp/document.h"

void test_lsp_document() {
    using namespace virex::lsp;

    document doc("file:///tmp/a.vx", "a\xf0\x9f\x98\x80" "b\r\nsecond\n\n", 7);
    require_eq(static_cast<std::int64_t>(doc.line_count()), 4,
               "four physical lines");
    require_str(doc.line_text(0), "a\xf0\x9f\x98\x80" "b",
                "crlf is stripped from line text");
    require_str(doc.line_text(1), "second", "second line text");
    require_str(doc.line_text(2), "", "blank line text");
    require_str(doc.line_text(3), "", "trailing blank line");
    require_eq(static_cast<std::int64_t>(doc.version()), 7, "version is kept");
    require_str(doc.uri(), "file:///tmp/a.vx", "uri is kept");

    // a is one utf-16 unit, the emoji is two, and b starts at unit three
    text_position position;
    position.line = 0;
    position.character = 3;
    std::size_t offset = 0;
    require(doc.offset_at(position, offset), "position maps to an offset");
    require_eq(static_cast<std::int64_t>(offset), 5,
               "utf-16 columns map past a four byte emoji");

    position.character = 4;
    require(doc.offset_at(position, offset), "end of word maps");
    require_eq(static_cast<std::int64_t>(offset), 6, "end offset follows b");

    const text_position start = doc.position_at(5);
    require_eq(static_cast<std::int64_t>(start.line), 0, "offset line");
    require_eq(static_cast<std::int64_t>(start.character), 3,
               "offset is reported in utf-16 units");

    position.character = 99;
    require(doc.offset_at(position, offset), "long columns clamp");
    require_eq(static_cast<std::int64_t>(offset),
               static_cast<std::int64_t>(doc.line_end(0)),
               "a stale column lands at the line end");

    text_position missing;
    missing.line = 99;
    require(!doc.offset_at(missing, offset), "missing line is rejected");

    document words("file:///tmp/b.vx",
                   "let value = helper(1);\nreturn value;\n");
    std::size_t begin = 0;
    std::size_t length = 0;
    require(words.word_at(9, begin, length), "word under a cursor");
    require_str(words.text().substr(begin, length), "value", "word name");
    require(words.word_at(3, begin, length), "cursor after a word");
    require_str(words.text().substr(begin, length), "let", "left word wins");
    require(!words.word_at(11, begin, length), "punctuation is not a word");
    require(!words.word_at(words.text().size(), begin, length),
            "end of file without a word is empty");

    const text_range range = words.range_of(4, 5);
    require_eq(static_cast<std::int64_t>(range.start.character), 4,
               "range start");
    require_eq(static_cast<std::int64_t>(range.end.character), 9,
               "range end");

    doc.update_full("one\ntwo\n", 8);
    require_eq(static_cast<std::int64_t>(doc.line_count()), 3,
               "full update reindexes lines");
    require_str(doc.line_text(1), "two", "updated line text");
    require_eq(static_cast<std::int64_t>(doc.version()), 8,
               "update changes the version");
}
