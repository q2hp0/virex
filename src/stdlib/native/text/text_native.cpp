#include "stdlib/native/text/text_native.h"

#include "stdlib/native/native_util.h"
#include "stdlib/native/text/utf8.h"

#include <cctype>
#include <cstdint>
#include <string>
#include <vector>

namespace virex {

namespace {

using native::text;
using native::want_int;
using native::want_list;
using native::want_text;

bool space(unsigned char c) {
    return std::isspace(c) != 0;
}

value n_trim_start(native_context& ctx, const value* args, std::size_t) {
    const std::string source = want_text(ctx, args[0], "text_trim_start");
    std::size_t at = 0;
    while (at < source.size() &&
           space(static_cast<unsigned char>(source[at]))) {
        ++at;
    }
    return text(ctx, source.substr(at));
}

value n_trim_end(native_context& ctx, const value* args, std::size_t) {
    const std::string source = want_text(ctx, args[0], "text_trim_end");
    std::size_t end = source.size();
    while (end > 0 && space(static_cast<unsigned char>(source[end - 1]))) {
        --end;
    }
    return text(ctx, source.substr(0, end));
}

value n_lines(native_context& ctx, const value* args, std::size_t) {
    const std::string source = want_text(ctx, args[0], "text_lines");
    std::vector<std::string> lines;
    std::size_t at = 0;
    while (at <= source.size()) {
        const std::size_t newline = source.find('\n', at);
        const std::size_t stop =
            newline == std::string::npos ? source.size() : newline;
        std::string line = source.substr(at, stop - at);
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        lines.push_back(line);
        if (newline == std::string::npos) {
            break;
        }
        at = newline + 1;
        if (at == source.size()) {
            // a trailing newline does not invent one more empty line.
            break;
        }
    }
    if (source.empty()) {
        lines.clear();
    }
    return native::list_of_text(ctx, lines);
}

value n_words(native_context& ctx, const value* args, std::size_t) {
    const std::string source = want_text(ctx, args[0], "text_words");
    std::vector<std::string> words;
    std::size_t at = 0;
    while (at < source.size()) {
        while (at < source.size() && space(static_cast<unsigned char>(source[at]))) {
            ++at;
        }
        if (at == source.size()) {
            break;
        }
        const std::size_t begin = at;
        while (at < source.size() &&
               !space(static_cast<unsigned char>(source[at]))) {
            ++at;
        }
        words.push_back(source.substr(begin, at - begin));
    }
    return native::list_of_text(ctx, words);
}

value pad(native_context& ctx, const std::string& source, std::int64_t width,
          const std::string& fill, bool left, const char* what) {
    if (width < 0) {
        throw vm_error(std::string(what) + " expects a non negative width",
                       ctx.pc);
    }
    if (fill.empty()) {
        throw vm_error(std::string(what) + " expects a non empty fill", ctx.pc);
    }
    const std::size_t target = static_cast<std::size_t>(width);
    if (source.size() >= target) {
        return text(ctx, source);
    }
    std::string padding;
    const std::size_t need = target - source.size();
    while (padding.size() < need) {
        padding += fill;
    }
    padding.resize(need);
    return text(ctx, left ? padding + source : source + padding);
}

value n_pad_left(native_context& ctx, const value* args, std::size_t) {
    return pad(ctx, want_text(ctx, args[0], "text_pad_left"),
               want_int(ctx, args[1], "text_pad_left"),
               want_text(ctx, args[2], "text_pad_left"), true, "text_pad_left");
}

value n_pad_right(native_context& ctx, const value* args, std::size_t) {
    return pad(ctx, want_text(ctx, args[0], "text_pad_right"),
               want_int(ctx, args[1], "text_pad_right"),
               want_text(ctx, args[2], "text_pad_right"), false,
               "text_pad_right");
}

value n_is_ascii(native_context& ctx, const value* args, std::size_t) {
    const std::string source = want_text(ctx, args[0], "text_is_ascii");
    for (char c : source) {
        if (static_cast<unsigned char>(c) >= 0x80u) {
            return make_int(0);
        }
    }
    return make_int(1);
}

value n_utf8_valid(native_context& ctx, const value* args, std::size_t) {
    return make_int(
        unicode::valid(want_text(ctx, args[0], "text_utf8_valid")) ? 1 : 0);
}

value n_utf8_count(native_context& ctx, const value* args, std::size_t) {
    std::size_t count = 0;
    if (!unicode::count(want_text(ctx, args[0], "text_utf8_count"), count)) {
        throw vm_error("text_utf8_count: invalid utf-8", ctx.pc);
    }
    return make_int(static_cast<std::int64_t>(count));
}

value n_utf8_codepoints(native_context& ctx, const value* args, std::size_t) {
    std::vector<std::uint32_t> points;
    if (!unicode::decode(want_text(ctx, args[0], "text_utf8_codepoints"),
                         points)) {
        throw vm_error("text_utf8_codepoints: invalid utf-8", ctx.pc);
    }
    std::vector<value> out;
    out.reserve(points.size());
    for (std::uint32_t point : points) {
        out.push_back(make_int(static_cast<std::int64_t>(point)));
    }
    return native::list(ctx, out);
}

value n_utf8_from_codepoints(native_context& ctx, const value* args,
                             std::size_t) {
    object_header* list = want_list(ctx, args[0], "text_utf8_from_codepoints");
    std::vector<std::uint32_t> points;
    points.reserve(list->length);
    for (std::uint32_t i = 0; i < list->length; ++i) {
        const std::int64_t point_value = want_int(
            ctx, list_data(list)[i], "text_utf8_from_codepoints");
        if (point_value < 0 || point_value > 0x10ffff) {
            throw vm_error("text_utf8_from_codepoints: point is out of range",
                           ctx.pc);
        }
        points.push_back(static_cast<std::uint32_t>(point_value));
    }
    std::string out;
    if (!unicode::encode(points, out)) {
        throw vm_error("text_utf8_from_codepoints: invalid code point", ctx.pc);
    }
    return text(ctx, out);
}

} // namespace

const native_entry text_native_table[] = {
    {"text_trim_start", 1, n_trim_start},
    {"text_trim_end", 1, n_trim_end},
    {"text_lines", 1, n_lines},
    {"text_words", 1, n_words},
    {"text_pad_left", 3, n_pad_left},
    {"text_pad_right", 3, n_pad_right},
    {"text_is_ascii", 1, n_is_ascii},
    {"text_utf8_valid", 1, n_utf8_valid},
    {"text_utf8_count", 1, n_utf8_count},
    {"text_utf8_codepoints", 1, n_utf8_codepoints},
    {"text_utf8_from_codepoints", 1, n_utf8_from_codepoints},
};

const std::size_t text_native_count =
    sizeof(text_native_table) / sizeof(text_native_table[0]);

} // namespace virex
