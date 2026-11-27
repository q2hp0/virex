#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace gocpp {

enum : unsigned int {
    tabwriter_filter_html = 1u,
    tabwriter_strip_escape = 2u,
    tabwriter_align_right = 4u,
    tabwriter_discard_empty_columns = 8u,
    tabwriter_tab_indent = 16u,
    tabwriter_debug = 32u,
};

constexpr std::int32_t tabwriter_escape = 0xff;

struct TabWriter {
    IoWriteFn output;
    int minwidth = 0;
    int tabwidth = 8;
    int padding = 0;
    unsigned char padchar = ' ';
    unsigned int flags = 0;

    std::string buf;
};

inline TabWriter* tabwriter_init(TabWriter* b, const IoWriteFn& output,
                                 std::int64_t minwidth, std::int64_t tabwidth,
                                 std::int64_t padding, std::int64_t padchar,
                                 std::int64_t flags) {
    if (b == nullptr) b = new TabWriter();
    b->output = output;
    b->minwidth = minwidth < 0 ? 0 : static_cast<int>(minwidth);
    b->tabwidth = tabwidth <= 0 ? 0 : static_cast<int>(tabwidth);
    b->padding = padding < 0 ? 0 : static_cast<int>(padding);
    int pc = static_cast<int>(padchar);
    if (pc <= 0) pc = ' ';
    b->padchar = static_cast<unsigned char>(pc & 0xff);
    b->flags = static_cast<unsigned int>(flags);
    b->buf.clear();
    return b;
}

template <typename W>
inline TabWriter* tabwriter_init(TabWriter* b, W* output,
                                 std::int64_t minwidth, std::int64_t tabwidth,
                                 std::int64_t padding, std::int64_t padchar,
                                 std::int64_t flags) {
    return tabwriter_init(b, io_writer_fn(output), minwidth, tabwidth, padding,
                          padchar, flags);
}

inline TabWriter* tabwriter_new_writer(const IoWriteFn& output,
                                       std::int64_t minwidth,
                                       std::int64_t tabwidth,
                                       std::int64_t padding,
                                       std::int64_t padchar,
                                       std::int64_t flags) {
    return tabwriter_init(new TabWriter(), output, minwidth, tabwidth, padding,
                          padchar, flags);
}

template <typename W>
inline TabWriter* tabwriter_new_writer(W* output, std::int64_t minwidth,
                                       std::int64_t tabwidth,
                                       std::int64_t padding,
                                       std::int64_t padchar,
                                       std::int64_t flags) {
    return tabwriter_new_writer(io_writer_fn(output), minwidth, tabwidth,
                                padding, padchar, flags);
}

inline std::size_t tabwriter_rune_len(unsigned char c) {
    if ((c & 0x80u) == 0x00u) return 1;
    if ((c & 0xe0u) == 0xc0u) return 2;
    if ((c & 0xf0u) == 0xe0u) return 3;
    if ((c & 0xf8u) == 0xf0u) return 4;
    return 1;
}

inline int tabwriter_display_width(const std::string& s, unsigned int flags) {
    int w = 0;
    bool in_html = false;
    bool esc = false;
    for (std::size_t i = 0; i < s.size();) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        std::size_t rl = tabwriter_rune_len(c);
        if (i + rl > s.size()) rl = s.size() - i;
        if ((flags & tabwriter_strip_escape) != 0) {
            if (esc) {
                w += 1;
                esc = false;
                i += rl;
                continue;
            }
            if (c == 0xff) {
                esc = true;
                i += 1;
                continue;
            }
        }
        if ((flags & tabwriter_filter_html) != 0) {
            if (c == '<' || in_html) {
                if (c == '<') in_html = true;
                if (c == '>') in_html = false;
                i += rl;
                continue;
            }
        }
        w += 1;
        i += rl;
    }
    return w;
}

inline std::string tabwriter_text_out(const std::string& s, unsigned int flags) {
    if ((flags & tabwriter_strip_escape) == 0) return s;
    std::string out;
    out.reserve(s.size());
    bool esc = false;
    for (std::size_t i = 0; i < s.size();) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        std::size_t rl = tabwriter_rune_len(c);
        if (i + rl > s.size()) rl = s.size() - i;
        if (esc) {
            out.append(s, i, rl);
            esc = false;
            i += rl;
            continue;
        }
        if (c == 0xff) {
            esc = true;
            i += 1;
            continue;
        }
        out.append(s, i, rl);
        i += rl;
    }
    return out;
}

struct TabCell {
    std::string raw;
};

struct TabLine {
    std::vector<TabCell> cells;
    bool ends_with_tab = false;
    char term = '\n'; // '\n', '\v', '\f', or 0 for no terminator
    bool hard = false;
};

inline Error tabwriter_write_out(TabWriter* b, const std::string& s) {
    if (!b || !b->output) return Error{};
    auto r = b->output(s.data(), s.size());
    return std::get<1>(r);
}

inline void tabwriter_add_padding(std::string& out, int n, char ch) {
    if (n > 0) out.append(static_cast<std::size_t>(n), ch);
}

inline Error tabwriter_flush(TabWriter* b) {
    if (b == nullptr) return Error{};

    // split buffer into logical lines, keeping terminators
    std::vector<TabLine> lines;
    std::size_t start = 0;
    for (std::size_t i = 0; i <= b->buf.size(); ++i) {
        char ch = (i < b->buf.size()) ? b->buf[i] : '\0';
        bool brk = (ch == '\n' || ch == '\v' || ch == '\f');
        bool end = (i == b->buf.size());
        if (!brk && !end) continue;

        std::string seg = b->buf.substr(start, i - start);
        TabLine line;
        line.hard = brk;
        line.term = brk ? ch : '\n';
        line.ends_with_tab = (!seg.empty() && seg.back() == '\t');

        std::vector<std::string> parts;
        std::size_t cs = 0;
        while (cs <= seg.size()) {
            std::size_t pos = seg.find('\t', cs);
            if (pos == std::string::npos) {
                parts.push_back(seg.substr(cs));
                break;
            }
            parts.push_back(seg.substr(cs, pos - cs));
            cs = pos + 1;
        }
        if (parts.empty()) parts.push_back("");

        if (line.ends_with_tab && !parts.empty()) {
            // trailing empty segment after final tab is not a separate column
            parts.pop_back();
        }
        for (auto& p : parts) {
            TabCell cell;
            cell.raw = std::move(p);
            line.cells.push_back(std::move(cell));
        }
        if (line.cells.empty()) {
            TabCell cell;
            cell.raw = "";
            line.cells.push_back(std::move(cell));
        }

        // discard empty columns if requested (before width calculation)
        if ((b->flags & tabwriter_discard_empty_columns) != 0 &&
            (b->flags & tabwriter_debug) == 0) {
            std::vector<TabCell> kept;
            kept.reserve(line.cells.size());
            std::size_t ncols0 = line.cells.size();
            for (std::size_t c = 0; c < ncols0; ++c) {
                bool terminated = (c + 1 < ncols0) || (line.ends_with_tab && c + 1 == ncols0);
                if (terminated) {
                    int w = tabwriter_display_width(line.cells[c].raw, b->flags);
                    std::string text = tabwriter_text_out(line.cells[c].raw, b->flags);
                    if (w == 0 && text.empty()) {
                        continue;
                    }
                }
                kept.push_back(std::move(line.cells[c]));
            }
            line.cells.swap(kept);
            if (line.cells.empty()) {
                TabCell cell; cell.raw = ""; line.cells.push_back(std::move(cell));
                line.ends_with_tab = false;
            }
        }

        lines.push_back(std::move(line));
        start = i + 1;
        if (end) break;
    }

    // compute column widths across all lines for tab-terminated cells
    std::vector<int> colwidths;
    for (const auto& line : lines) {
        std::size_t ncols = line.cells.size();
        for (std::size_t c = 0; c < ncols; ++c) {
            bool terminated = (c + 1 < ncols) || (line.ends_with_tab && c + 1 == ncols);
            if (!terminated) continue;
            int w = tabwriter_display_width(line.cells[c].raw, b->flags);
            if (c >= colwidths.size()) colwidths.resize(c + 1, 0);
            if (w > colwidths[c]) colwidths[c] = w;
        }
    }
    for (std::size_t c = 0; c < colwidths.size(); ++c) {
        if (colwidths[c] < b->minwidth) colwidths[c] = b->minwidth;
    }

    Error err;
    for (const auto& line : lines) {
        std::string out;
        std::size_t ncols = line.cells.size();
        for (std::size_t c = 0; c < ncols; ++c) {
            bool terminated = (c + 1 < ncols) || (line.ends_with_tab && c + 1 == ncols);
            const std::string& raw = line.cells[c].raw;
            std::string text = tabwriter_text_out(raw, b->flags);
            int w = tabwriter_display_width(raw, b->flags);

            if (!terminated) {
                out += text;
                continue;
            }

            int colw = (c < colwidths.size()) ? colwidths[c] : std::max(b->minwidth, w);
            if (colw < b->minwidth) colw = b->minwidth;
            int pad = colw - w;
            if (pad < 0) pad = 0;

            if ((b->flags & tabwriter_debug) != 0) {
                if ((b->flags & tabwriter_align_right) != 0) {
                    tabwriter_add_padding(out, pad + b->padding, static_cast<char>(b->padchar));
                    out += text;
                } else {
                    out += text;
                    tabwriter_add_padding(out, pad + b->padding, static_cast<char>(b->padchar));
                }
                out += '|';
            } else {
                if ((b->flags & tabwriter_align_right) != 0) {
                    tabwriter_add_padding(out, pad, static_cast<char>(b->padchar));
                    out += text;
                } else {
                    out += text;
                    tabwriter_add_padding(out, pad, static_cast<char>(b->padchar));
                }
                int slot = colw + b->padding;
                int n = b->padding;
                if (b->tabwidth > 0) {
                    int rem = slot % b->tabwidth;
                    if (rem == 0) {
                        n = b->padding;
                    } else {
                        n = b->padding + (b->tabwidth - rem);
                    }
                }
                if (n < b->padding) n = b->padding;
                if ((b->flags & tabwriter_tab_indent) != 0) {
                    if (b->tabwidth > 0) {
                        int written = 0;
                        while (written < n) {
                            out += '\t';
                            written += b->tabwidth;
                        }
                    } else {
                        tabwriter_add_padding(out, n, '\t');
                    }
                } else {
                    tabwriter_add_padding(out, n, static_cast<char>(b->padchar));
                }
            }
        }
        if (line.hard) out += line.term;

        Error e = tabwriter_write_out(b, out);
        if (err.is_nil() && !e.is_nil()) err = e;
    }

    b->buf.clear();
    return err;
}

inline std::tuple<std::int64_t, Error> tabwriter_write(TabWriter* b,
                                                       const void* data,
                                                       std::size_t len) {
    if (b == nullptr) {
        return std::make_tuple(static_cast<std::int64_t>(0), Error{});
    }
    if (len > 0 && data != nullptr) {
        b->buf.append(static_cast<const char*>(data), len);
    }
    return std::make_tuple(static_cast<std::int64_t>(len), Error{});
}

inline std::tuple<std::int64_t, Error> tabwriter_write(TabWriter* b,
                                                       Slice<std::uint8_t> p) {
    if (p.len <= 0) {
        return std::make_tuple(static_cast<std::int64_t>(0), Error{});
    }
    return tabwriter_write(b,
                           p.buf ? static_cast<const void*>(p.buf->data() + p.off)
                                 : nullptr,
                           static_cast<std::size_t>(p.len));
}

inline std::tuple<std::int64_t, Error> io_write_raw(TabWriter* b,
                                                    const void* data,
                                                    std::size_t len) {
    return tabwriter_write(b, data, len);
}

inline std::tuple<std::int64_t, Error> io_write_string(TabWriter* b,
                                                       const std::string& s) {
    return tabwriter_write(b, s.data(), s.size());
}

template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprint(TabWriter* w,
                                                  const Args&... args) {
    return io_write_string(w, sprint(args...));
}

template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprintln(TabWriter* w,
                                                    const Args&... args) {
    return io_write_string(w, sprintln(args...));
}

template <typename... Args>
inline std::tuple<std::int64_t, Error> fmt_fprintf(TabWriter* w,
                                                   const std::string& fmt,
                                                   const Args&... args) {
    return io_write_string(w, sprintf(fmt, args...));
}

} // namespace gocpp
