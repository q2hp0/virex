#include "stdlib/native/term/term_native.h"

#include "stdlib/native/native_util.h"

#include <sys/ioctl.h>
#include <unistd.h>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

namespace virex {

namespace {

using native::text;
using native::want_int;
using native::want_list;
using native::want_text;

int env_number(const char* name, int fallback) {
    const char* raw = std::getenv(name);
    if (raw == nullptr || *raw == '\0') {
        return fallback;
    }
    char* stop = nullptr;
    const long value = std::strtol(raw, &stop, 10);
    if (stop == nullptr || *stop != '\0' || value <= 0 || value > 10000) {
        return fallback;
    }
    return static_cast<int>(value);
}

bool window_size(int& width, int& height) {
    struct winsize size{};
    if (::ioctl(STDOUT_FILENO, TIOCGWINSZ, &size) != 0) {
        return false;
    }
    if (size.ws_col != 0) {
        width = size.ws_col;
    }
    if (size.ws_row != 0) {
        height = size.ws_row;
    }
    return width > 0 || height > 0;
}

value n_is_tty(native_context& ctx, const value*, std::size_t) {
    if (!ctx.allow_env) {
        return make_int(0);
    }
    return make_int(::isatty(STDOUT_FILENO) != 0 ? 1 : 0);
}

value n_width(native_context& ctx, const value*, std::size_t) {
    if (!ctx.allow_env) {
        return make_int(80);
    }
    int width = 0;
    int height = 0;
    if (!window_size(width, height) || width <= 0) {
        width = env_number("COLUMNS", 80);
    }
    return make_int(width);
}

value n_height(native_context& ctx, const value*, std::size_t) {
    if (!ctx.allow_env) {
        return make_int(24);
    }
    int width = 0;
    int height = 0;
    if (!window_size(width, height) || height <= 0) {
        height = env_number("LINES", 24);
    }
    return make_int(height);
}

value n_supports_color(native_context& ctx, const value*, std::size_t) {
    if (!ctx.allow_env) {
        return make_int(0);
    }
    if (::isatty(STDOUT_FILENO) == 0) {
        return make_int(0);
    }
    if (std::getenv("NO_COLOR") != nullptr) {
        return make_int(0);
    }
    const char* term = std::getenv("TERM");
    if (term == nullptr || *term == '\0' || std::string(term) == "dumb") {
        return make_int(0);
    }
    return make_int(1);
}

std::string strip_escapes(const std::string& source) {
    std::string out;
    out.reserve(source.size());
    std::size_t i = 0;
    while (i < source.size()) {
        const unsigned char c = static_cast<unsigned char>(source[i]);
        if (c != 0x1b || i + 1 >= source.size()) {
            out.push_back(static_cast<char>(c));
            ++i;
            continue;
        }
        const char next = source[i + 1];
        if (next == '[') {
            // csi ends at the first byte in the 0x40..0x7e range
            std::size_t j = i + 2;
            while (j < source.size()) {
                const unsigned char b = static_cast<unsigned char>(source[j]);
                if (b >= 0x40 && b <= 0x7e) {
                    ++j;
                    break;
                }
                ++j;
            }
            i = j;
            continue;
        }
        if (next == ']') {
            // osc ends at bel or at the two byte string terminator
            std::size_t j = i + 2;
            while (j < source.size()) {
                if (source[j] == '\a') {
                    ++j;
                    break;
                }
                if (source[j] == 0x1b && j + 1 < source.size() &&
                    source[j + 1] == '\\') {
                    j += 2;
                    break;
                }
                ++j;
            }
            i = j;
            continue;
        }
        i += 2;
    }
    return out;
}

value n_strip(native_context& ctx, const value* args, std::size_t) {
    return text(ctx, strip_escapes(want_text(ctx, args[0], "term_strip")));
}

value n_visible_len(native_context& ctx, const value* args, std::size_t) {
    const std::string plain = strip_escapes(want_text(ctx, args[0],
                                                     "term_visible_len"));
    std::int64_t count = 0;
    for (char c : plain) {
        if ((static_cast<unsigned char>(c) & 0xc0u) != 0x80u) {
            ++count;
        }
    }
    return make_int(count);
}

value n_color(native_context& ctx, const value* args, std::size_t) {
    const std::string body = want_text(ctx, args[0], "term_color");
    const std::int64_t code = want_int(ctx, args[1], "term_color");
    if (code < 0 || code > 255) {
        throw vm_error("term_color: code must be between 0 and 255", ctx.pc);
    }
    return text(ctx, "\x1b[" + std::to_string(code) + "m" + body + "\x1b[0m");
}

int style_code(const std::string& name, bool& known) {
    known = true;
    if (name == "reset") return 0;
    if (name == "bold") return 1;
    if (name == "dim") return 2;
    if (name == "italic") return 3;
    if (name == "underline") return 4;
    if (name == "blink") return 5;
    if (name == "reverse") return 7;
    if (name == "hidden") return 8;
    if (name == "strike") return 9;
    static const char* colors[] = {"black", "red",     "green", "yellow",
                                   "blue",  "magenta", "cyan",  "white"};
    for (int i = 0; i < 8; ++i) {
        if (name == colors[i]) return 30 + i;
        if (name == std::string("bg_") + colors[i]) return 40 + i;
        if (name == std::string("bright_") + colors[i]) return 90 + i;
        if (name == std::string("bg_bright_") + colors[i]) return 100 + i;
    }
    if (name.rfind("fg:", 0) == 0 || name.rfind("bg:", 0) == 0) {
        const std::size_t at = 3;
        char* stop = nullptr;
        const long value = std::strtol(name.c_str() + at, &stop, 10);
        if (stop != nullptr && *stop == '\0' && value >= 0 && value <= 255) {
            return (name[0] == 'f' ? 38 : 48) * 1000 +
                   static_cast<int>(value);
        }
    }
    known = false;
    return 0;
}

value n_style(native_context& ctx, const value* args, std::size_t) {
    const std::string body = want_text(ctx, args[0], "term_style");
    object_header* attrs = want_list(ctx, args[1], "term_style");
    std::string codes;
    for (std::uint32_t i = 0; i < attrs->length; ++i) {
        const std::string name = want_text(ctx, list_data(attrs)[i], "term_style");
        bool known = false;
        const int code = style_code(name, known);
        if (!known) {
            throw vm_error("term_style: unknown attribute " + name, ctx.pc);
        }
        if (!codes.empty()) {
            codes.push_back(';');
        }
        if (code >= 48000) {
            codes += "48;5;";
            codes += std::to_string(code - 48000);
        } else if (code >= 38000) {
            codes += "38;5;";
            codes += std::to_string(code - 38000);
        } else {
            codes += std::to_string(code);
        }
    }
    if (codes.empty()) {
        return text(ctx, body);
    }
    return text(ctx, "\x1b[" + codes + "m" + body + "\x1b[0m");
}

value n_cursor(native_context& ctx, const value* args, std::size_t) {
    const std::int64_t row = want_int(ctx, args[0], "term_cursor");
    const std::int64_t column = want_int(ctx, args[1], "term_cursor");
    if (row < 1 || column < 1) {
        throw vm_error("term_cursor: row and column start at 1", ctx.pc);
    }
    return text(ctx, "\x1b[" + std::to_string(row) + ";" +
                        std::to_string(column) + "H");
}

value n_clear(native_context& ctx, const value*, std::size_t) {
    return text(ctx, "\x1b[2J\x1b[H");
}

value n_link(native_context& ctx, const value* args, std::size_t) {
    const std::string body = want_text(ctx, args[0], "term_link");
    const std::string url = want_text(ctx, args[1], "term_link");
    for (unsigned char c : url) {
        if (c < 0x20 || c == 0x7f) {
            throw vm_error("term_link: url contains a control character",
                           ctx.pc);
        }
    }
    return text(ctx, "\x1b]8;;" + url + "\x1b\\" + body + "\x1b]8;;\x1b\\");
}

} // namespace

const native_entry term_native_table[] = {
    {"term_is_tty", 0, n_is_tty},
    {"term_width", 0, n_width},
    {"term_height", 0, n_height},
    {"term_supports_color", 0, n_supports_color},
    {"term_strip", 1, n_strip},
    {"term_visible_len", 1, n_visible_len},
    {"term_color", 2, n_color},
    {"term_style", 2, n_style},
    {"term_cursor", 2, n_cursor},
    {"term_clear", 0, n_clear},
    {"term_link", 2, n_link},
};

const std::size_t term_native_count =
    sizeof(term_native_table) / sizeof(term_native_table[0]);

} // namespace virex
