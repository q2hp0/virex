#pragma once

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <tuple>
#include <utility>

namespace gocpp {

struct GoScannerPosition {
    std::string Filename;
    std::int64_t Offset = 0;
    std::int64_t Line = 0;
    std::int64_t Column = 0;
};

inline bool scanner_position_is_valid(const GoScannerPosition& pos) {
    return pos.Line > 0;
}

inline bool scanner_position_is_valid(const GoScannerPosition* pos) {
    if (pos == nullptr) return false;
    return pos->Line > 0;
}

inline std::string scanner_position_string(const GoScannerPosition& pos) {
    std::string s = pos.Filename.empty() ? std::string("<input>") : pos.Filename;
    if (scanner_position_is_valid(pos)) {
        char buf[64];
        std::snprintf(buf, sizeof(buf), ":%lld:%lld",
                      static_cast<long long>(pos.Line),
                      static_cast<long long>(pos.Column));
        s += buf;
    }
    return s;
}

inline std::string scanner_position_string(const GoScannerPosition* pos) {
    if (pos == nullptr) return std::string("<input>");
    return scanner_position_string(*pos);
}

// token constants match text/scanner values.
inline constexpr std::int32_t scanner_EOF = -1;
inline constexpr std::int32_t scanner_Ident = -2;
inline constexpr std::int32_t scanner_Int = -3;
inline constexpr std::int32_t scanner_Float = -4;
inline constexpr std::int32_t scanner_Char = -5;
inline constexpr std::int32_t scanner_String = -6;
inline constexpr std::int32_t scanner_RawString = -7;
inline constexpr std::int32_t scanner_Comment = -8;

// mode bits
inline constexpr std::uint64_t scanner_ScanIdents = 1ull << static_cast<unsigned>(-scanner_Ident);
inline constexpr std::uint64_t scanner_ScanInts = 1ull << static_cast<unsigned>(-scanner_Int);
inline constexpr std::uint64_t scanner_ScanFloats = 1ull << static_cast<unsigned>(-scanner_Float);
inline constexpr std::uint64_t scanner_ScanChars = 1ull << static_cast<unsigned>(-scanner_Char);
inline constexpr std::uint64_t scanner_ScanStrings = 1ull << static_cast<unsigned>(-scanner_String);
inline constexpr std::uint64_t scanner_ScanRawStrings = 1ull << static_cast<unsigned>(-scanner_RawString);
inline constexpr std::uint64_t scanner_ScanComments = 1ull << static_cast<unsigned>(-scanner_Comment);
inline constexpr std::uint64_t scanner_SkipComments = 1ull << 9;
inline constexpr std::uint64_t scanner_GoTokens = scanner_ScanIdents | scanner_ScanFloats | scanner_ScanChars | scanner_ScanStrings | scanner_ScanRawStrings | scanner_ScanComments | scanner_SkipComments;
inline constexpr std::uint64_t scanner_GoWhitespace = (1ull << '\t') | (1ull << '\n') | (1ull << '\r') | (1ull << ' ');

inline std::string scanner_token_string(std::int32_t tok) {
    switch (tok) {
        case scanner_EOF: return std::string("EOF");
        case scanner_Ident: return std::string("Ident");
        case scanner_Int: return std::string("Int");
        case scanner_Float: return std::string("Float");
        case scanner_Char: return std::string("Char");
        case scanner_String: return std::string("String");
        case scanner_RawString: return std::string("RawString");
        case scanner_Comment: return std::string("Comment");
        default: break;
    }
    std::int32_t r = tok;
    if (r < 0) r = 0xFFFD;
    std::string out = "\"";
    if (r == '\\') out += "\\\\";
    else if (r == '"') out += "\\\"";
    else if (r == '\n') out += "\\n";
    else if (r == '\r') out += "\\r";
    else if (r == '\t') out += "\\t";
    else if (r >= 0x20 && r <= 0x7e) out += static_cast<char>(r);
    else {
        char buf[16];
        if (r <= 0xFF) std::snprintf(buf, sizeof(buf), "\\x%02x", static_cast<unsigned>(r));
        else if (r <= 0xFFFF) std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned>(r));
        else std::snprintf(buf, sizeof(buf), "\\U%08x", static_cast<unsigned>(r));
        out += buf;
    }
    out += "\"";
    return out;
}

inline bool scanner_is_decimal(std::int32_t ch) { return ch >= '0' && ch <= '9'; }
inline std::int32_t scanner_lower(std::int32_t ch) {
    if (ch >= 'A' && ch <= 'Z') return ch - 'A' + 'a';
    return ch;
}
inline bool scanner_is_hex(std::int32_t ch) {
    return scanner_is_decimal(ch) || (scanner_lower(ch) >= 'a' && scanner_lower(ch) <= 'f');
}
inline int scanner_digit_val(std::int32_t ch) {
    if (ch >= '0' && ch <= '9') return ch - '0';
    std::int32_t lc = scanner_lower(ch);
    if (lc >= 'a' && lc <= 'f') return lc - 'a' + 10;
    return 16;
}

inline bool scanner_utf8_full(const unsigned char* p, std::size_t n) {
    if (n == 0) return false;
    unsigned char c = p[0];
    if (c < 0x80) return true;
    std::size_t need = 0;
    if ((c & 0xE0) == 0xC0) need = 2;
    else if ((c & 0xF0) == 0xE0) need = 3;
    else if ((c & 0xF8) == 0xF0) need = 4;
    else return true;
    return n >= need;
}

inline std::pair<std::int32_t,int> scanner_utf8_decode(const unsigned char* p, std::size_t n) {
    if (n == 0) return {0xFFFD, 0};
    unsigned char c0 = p[0];
    if (c0 < 0x80) return {c0, 1};
    if ((c0 & 0xE0) == 0xC0) {
        if (n < 2) return {0xFFFD, 1};
        unsigned char c1 = p[1];
        if ((c1 & 0xC0) != 0x80) return {0xFFFD, 1};
        std::int32_t r = ((c0 & 0x1F) << 6) | (c1 & 0x3F);
        if (r < 0x80) return {0xFFFD, 1};
        return {r, 2};
    }
    if ((c0 & 0xF0) == 0xE0) {
        if (n < 3) return {0xFFFD, 1};
        unsigned char c1 = p[1], c2 = p[2];
        if ((c1 & 0xC0) != 0x80 || (c2 & 0xC0) != 0x80) return {0xFFFD, 1};
        std::int32_t r = ((c0 & 0x0F) << 12) | ((c1 & 0x3F) << 6) | (c2 & 0x3F);
        if (r < 0x800 || (r >= 0xD800 && r <= 0xDFFF)) return {0xFFFD, 1};
        return {r, 3};
    }
    if ((c0 & 0xF8) == 0xF0) {
        if (n < 4) return {0xFFFD, 1};
        unsigned char c1 = p[1], c2 = p[2], c3 = p[3];
        if ((c1 & 0xC0) != 0x80 || (c2 & 0xC0) != 0x80 || (c3 & 0xC0) != 0x80) return {0xFFFD, 1};
        std::int32_t r = ((c0 & 0x07) << 18) | ((c1 & 0x3F) << 12) | ((c2 & 0x3F) << 6) | (c3 & 0x3F);
        if (r < 0x10000 || r > 0x10FFFF) return {0xFFFD, 1};
        return {r, 4};
    }
    return {0xFFFD, 1};
}

struct GoScanner {
    // embedded Position: token start
    GoScannerPosition Position;

    std::function<std::tuple<std::int64_t, Error>(void*, std::size_t)> src_read;

    static const std::size_t bufLen = 1024;
    unsigned char srcBuf[bufLen + 1];
    std::int64_t srcPos = 0;
    std::int64_t srcEnd = 0;

    std::int64_t srcBufOffset = 0;
    std::int64_t line = 1;
    std::int64_t column = 0;
    std::int64_t lastLineLen = 0;
    std::int64_t lastCharLen = 0;

    std::string tokBuf;
    std::int64_t tokPos = -1;
    std::int64_t tokEnd = 0;

    std::int32_t ch = -2; // lookahead

    std::int64_t ErrorCount = 0;
    std::uint64_t Mode = scanner_GoTokens;
    std::uint64_t Whitespace = scanner_GoWhitespace;

    GoScanner() { srcBuf[0] = 0x80; }
};

inline std::string scanner_token_text(GoScanner* s);

inline GoScannerPosition scanner_pos(GoScanner* s) {
    GoScannerPosition pos;
    if (s == nullptr) return pos;
    pos.Filename = s->Position.Filename;
    pos.Offset = s->srcBufOffset + s->srcPos - s->lastCharLen;
    if (s->column > 0) {
        pos.Line = s->line;
        pos.Column = s->column;
    } else if (s->lastLineLen > 0) {
        pos.Line = s->line - 1;
        pos.Column = s->lastLineLen;
    } else {
        pos.Line = 1;
        pos.Column = 1;
    }
    return pos;
}

inline void scanner_error(GoScanner* s, const std::string& msg) {
    if (s == nullptr) return;
    s->tokEnd = s->srcPos - s->lastCharLen;
    s->ErrorCount++;
    GoScannerPosition pos = s->Position;
    if (!scanner_position_is_valid(pos)) {
        pos = scanner_pos(s);
    }
    std::fprintf(stderr, "%s: %s\n", scanner_position_string(pos).c_str(), msg.c_str());
}

inline std::int32_t scanner_next(GoScanner* s) {
    std::int32_t ch = s->srcBuf[s->srcPos];
    std::int64_t width = 1;
    if (static_cast<unsigned char>(ch) >= 0x80) {
        for (;;) {
            std::size_t avail = (s->srcEnd > s->srcPos) ? static_cast<std::size_t>(s->srcEnd - s->srcPos) : 0;
            if (s->srcPos + 4 <= s->srcEnd || scanner_utf8_full(s->srcBuf + s->srcPos, avail)) {
                break;
            }
            if (s->tokPos >= 0) {
                s->tokBuf.append(reinterpret_cast<char*>(s->srcBuf + s->tokPos),
                                 static_cast<std::size_t>(s->srcPos - s->tokPos));
                s->tokPos = 0;
            }
            std::int64_t rem = s->srcEnd - s->srcPos;
            if (rem > 0) {
                std::memmove(s->srcBuf, s->srcBuf + s->srcPos, static_cast<std::size_t>(rem));
            }
            s->srcBufOffset += s->srcPos;
            std::int64_t i = rem;
            if (s->src_read) {
                auto [n, err] = s->src_read(s->srcBuf + i, GoScanner::bufLen - static_cast<std::size_t>(i));
                s->srcPos = 0;
                s->srcEnd = i + n;
                s->srcBuf[s->srcEnd] = 0x80;
                if (!err.is_nil() && !(err.ident == -1)) {
                    scanner_error(s, err.msg);
                }
                if (n <= 0) {
                    if (s->srcEnd == 0) {
                        if (s->lastCharLen > 0) s->column++;
                        s->lastCharLen = 0;
                        return scanner_EOF;
                    }
                    break;
                }
            } else {
                s->srcPos = 0;
                s->srcEnd = i;
                s->srcBuf[s->srcEnd] = 0x80;
                if (s->srcEnd == 0) {
                    if (s->lastCharLen > 0) s->column++;
                    s->lastCharLen = 0;
                    return scanner_EOF;
                }
                break;
            }
        }
        ch = s->srcBuf[s->srcPos];
        if (static_cast<unsigned char>(ch) >= 0x80) {
            std::size_t avail = (s->srcEnd > s->srcPos) ? static_cast<std::size_t>(s->srcEnd - s->srcPos) : 0;
            auto dr = scanner_utf8_decode(s->srcBuf + s->srcPos, avail);
            ch = dr.first;
            width = dr.second;
            if (dr.first == 0xFFFD && dr.second == 1) {
                s->srcPos += width;
                s->lastCharLen = width;
                s->column++;
                scanner_error(s, "invalid UTF-8 encoding");
                return ch;
            }
        }
    }
    s->srcPos += width;
    s->lastCharLen = width;
    s->column++;
    if (ch == 0) {
        scanner_error(s, "invalid character NUL");
    } else if (ch == '\n') {
        s->line++;
        s->lastLineLen = s->column;
        s->column = 0;
    }
    return ch;
}

inline std::int32_t scanner_peek(GoScanner* s) {
    if (s == nullptr) return scanner_EOF;
    if (s->ch == -2) {
        s->ch = scanner_next(s);
        if (s->ch == 0xFEFF) {
            s->ch = scanner_next(s);
        }
    }
    return s->ch;
}

inline std::int32_t scanner_next_char(GoScanner* s) {
    if (s == nullptr) return scanner_EOF;
    s->tokPos = -1;
    s->Position.Line = 0;
    std::int32_t ch = scanner_peek(s);
    if (ch != scanner_EOF) {
        s->ch = scanner_next(s);
    }
    return ch;
}

inline bool scanner_is_ident_rune(GoScanner* s, std::int32_t ch, int i) {
    (void)s;
    if (ch == scanner_EOF) return false;
    if (ch == '_') return true;
    if (ch >= 'A' && ch <= 'Z') return true;
    if (ch >= 'a' && ch <= 'z') return true;
    if (ch >= '0' && ch <= '9') return i > 0;
    if (ch > 0x7f && ch != 0xFFFD) return true;
    return false;
}

inline std::int32_t scanner_scan_identifier(GoScanner* s) {
    std::int32_t ch = scanner_next(s);
    int i = 1;
    while (scanner_is_ident_rune(s, ch, i)) {
        ch = scanner_next(s);
        i++;
    }
    return ch;
}

inline std::string scanner_litname(std::int32_t prefix) {
    switch (prefix) {
        case 'x': return "hexadecimal literal";
        case 'o': case '0': return "octal literal";
        case 'b': return "binary literal";
        default: return "decimal literal";
    }
}

inline int scanner_invalid_sep(const std::string& x) {
    int x1 = ' ';
    char d = '.';
    std::size_t i = 0;
    if (x.size() >= 2 && x[0] == '0') {
        std::int32_t lc = scanner_lower(static_cast<unsigned char>(x[1]));
        if (lc == 'x' || lc == 'o' || lc == 'b') {
            x1 = lc;
            d = '0';
            i = 2;
        }
    }
    for (; i < x.size(); i++) {
        char p = d;
        unsigned char uc = static_cast<unsigned char>(x[i]);
        d = static_cast<char>(uc);
        if (d == '_') {
            if (p != '0') return static_cast<int>(i);
        } else if ((uc >= '0' && uc <= '9') || (x1 == 'x' && scanner_is_hex(uc))) {
            d = '0';
        } else {
            if (p == '_') return static_cast<int>(i) - 1;
            d = '.';
        }
    }
    if (d == '_') return static_cast<int>(x.size()) - 1;
    return -1;
}

inline std::pair<std::int32_t,int> scanner_digits(GoScanner* s, std::int32_t ch0, int base, std::int32_t* invalid) {
    std::int32_t ch = ch0;
    int digsep = 0;
    if (base <= 10) {
        std::int32_t maxd = '0' + base;
        while (scanner_is_decimal(ch) || ch == '_') {
            int ds = 1;
            if (ch == '_') {
                ds = 2;
            } else if (ch >= maxd && invalid && *invalid == 0) {
                *invalid = ch;
            }
            digsep |= ds;
            ch = scanner_next(s);
        }
    } else {
        while (scanner_is_hex(ch) || ch == '_') {
            int ds = 1;
            if (ch == '_') ds = 2;
            digsep |= ds;
            ch = scanner_next(s);
        }
    }
    return {ch, digsep};
}

inline std::string scanner_token_text_raw(GoScanner* s) {
    if (s == nullptr || s->tokPos < 0) return std::string();
    std::int64_t end = s->tokEnd;
    if (end < s->tokPos) end = s->tokPos;
    std::string out = s->tokBuf;
    out.append(reinterpret_cast<char*>(s->srcBuf + s->tokPos), static_cast<std::size_t>(end - s->tokPos));
    return out;
}

inline std::pair<std::int32_t, std::int32_t> scanner_scan_number(GoScanner* s, std::int32_t ch, bool seenDot) {
    int base = 10;
    std::int32_t prefix = 0;
    int digsep = 0;
    std::int32_t invalid = 0;
    std::int32_t tok;
    int ds = 0;
    if (!seenDot) {
        tok = scanner_Int;
        if (ch == '0') {
            ch = scanner_next(s);
            std::int32_t lc = scanner_lower(ch);
            if (lc == 'x') { ch = scanner_next(s); base = 16; prefix = 'x'; }
            else if (lc == 'o') { ch = scanner_next(s); base = 8; prefix = 'o'; }
            else if (lc == 'b') { ch = scanner_next(s); base = 2; prefix = 'b'; }
            else { base = 8; prefix = '0'; digsep = 1; }
        }
        auto r = scanner_digits(s, ch, base, &invalid);
        ch = r.first; ds = r.second; digsep |= ds;
        if (ch == '.' && (s->Mode & scanner_ScanFloats) != 0) {
            ch = scanner_next(s);
            seenDot = true;
        }
    } else {
        tok = scanner_Float;
    }
    if (seenDot) {
        tok = scanner_Float;
        if (prefix == 'o' || prefix == 'b') {
            scanner_error(s, std::string("invalid radix point in ") + scanner_litname(prefix));
        }
        auto r = scanner_digits(s, ch, base, &invalid);
        ch = r.first; ds = r.second; digsep |= ds;
    }
    if ((digsep & 1) == 0) {
        scanner_error(s, scanner_litname(prefix) + " has no digits");
    }
    std::int32_t e = scanner_lower(ch);
    if ((e == 'e' || e == 'p') && (s->Mode & scanner_ScanFloats) != 0) {
        if (e == 'e' && prefix != 0 && prefix != '0') {
            char buf[16]; std::snprintf(buf, sizeof(buf), "'%c'", static_cast<char>(ch));
            scanner_error(s, std::string(buf) + " exponent requires decimal mantissa");
        } else if (e == 'p' && prefix != 'x') {
            char buf[16]; std::snprintf(buf, sizeof(buf), "'%c'", static_cast<char>(ch));
            scanner_error(s, std::string(buf) + " exponent requires hexadecimal mantissa");
        }
        ch = scanner_next(s);
        tok = scanner_Float;
        if (ch == '+' || ch == '-') ch = scanner_next(s);
        auto r = scanner_digits(s, ch, 10, nullptr);
        ch = r.first; ds = r.second; digsep |= ds;
        if ((ds & 1) == 0) scanner_error(s, "exponent has no digits");
    } else if (prefix == 'x' && tok == scanner_Float) {
        scanner_error(s, "hexadecimal mantissa requires a 'p' exponent");
    }
    if (tok == scanner_Int && invalid != 0) {
        char buf[64];
        if (invalid >= 0x20 && invalid <= 0x7e)
            std::snprintf(buf, sizeof(buf), "invalid digit '%c' in %s", static_cast<char>(invalid), scanner_litname(prefix).c_str());
        else
            std::snprintf(buf, sizeof(buf), "invalid digit in %s", scanner_litname(prefix).c_str());
        scanner_error(s, buf);
    }
    if ((digsep & 2) != 0) {
        s->tokEnd = s->srcPos - s->lastCharLen;
        std::string tt = scanner_token_text_raw(s);
        if (scanner_invalid_sep(tt) >= 0) {
            scanner_error(s, "'_' must separate successive digits");
        }
    }
    return {tok, ch};
}

inline std::int32_t scanner_scan_digits_n(GoScanner* s, std::int32_t ch, int base, int n) {
    while (n > 0 && scanner_digit_val(ch) < base) {
        ch = scanner_next(s);
        n--;
    }
    if (n > 0) scanner_error(s, "invalid char escape");
    return ch;
}

inline std::int32_t scanner_scan_escape(GoScanner* s, std::int32_t quote) {
    std::int32_t ch = scanner_next(s);
    switch (ch) {
        case 'a': case 'b': case 'f': case 'n': case 'r': case 't': case 'v': case '\\':
            ch = scanner_next(s); break;
        case '0': case '1': case '2': case '3': case '4': case '5': case '6': case '7':
            ch = scanner_scan_digits_n(s, ch, 8, 3); break;
        case 'x':
            ch = scanner_scan_digits_n(s, scanner_next(s), 16, 2); break;
        case 'u':
            ch = scanner_scan_digits_n(s, scanner_next(s), 16, 4); break;
        case 'U':
            ch = scanner_scan_digits_n(s, scanner_next(s), 16, 8); break;
        default:
            if (ch == quote) { ch = scanner_next(s); }
            else { scanner_error(s, "invalid char escape"); }
            break;
    }
    return ch;
}

inline int scanner_scan_string(GoScanner* s, std::int32_t quote) {
    std::int32_t ch = scanner_next(s);
    int n = 0;
    while (ch != quote) {
        if (ch == '\n' || ch < 0 || ch == scanner_EOF) {
            scanner_error(s, "literal not terminated");
            return n;
        }
        if (ch == '\\') ch = scanner_scan_escape(s, quote);
        else ch = scanner_next(s);
        n++;
    }
    return n;
}

inline void scanner_scan_raw_string(GoScanner* s) {
    std::int32_t ch = scanner_next(s);
    while (ch != '`') {
        if (ch < 0 || ch == scanner_EOF) {
            scanner_error(s, "literal not terminated");
            return;
        }
        ch = scanner_next(s);
    }
}

inline void scanner_scan_char(GoScanner* s) {
    if (scanner_scan_string(s, '\'') != 1) {
        scanner_error(s, "invalid char literal");
    }
}

inline std::int32_t scanner_scan_comment(GoScanner* s, std::int32_t ch) {
    if (ch == '/') {
        ch = scanner_next(s);
        while (ch != '\n' && ch >= 0 && ch != scanner_EOF) {
            ch = scanner_next(s);
        }
        return ch;
    }
    ch = scanner_next(s);
    for (;;) {
        if (ch < 0 || ch == scanner_EOF) {
            scanner_error(s, "comment not terminated");
            break;
        }
        std::int32_t ch0 = ch;
        ch = scanner_next(s);
        if (ch0 == '*' && ch == '/') {
            ch = scanner_next(s);
            break;
        }
    }
    return ch;
}

template <typename T>
inline GoScanner* scanner_init(GoScanner* s, T* src) {
    if (s == nullptr) s = new GoScanner();
    if (src == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil pointer dereference"));
    }
    s->src_read = [src](void* data, std::size_t len) -> std::tuple<std::int64_t, Error> {
        return io_read_raw(src, data, len);
    };
    s->srcBuf[0] = 0x80;
    s->srcPos = 0;
    s->srcEnd = 0;
    s->srcBufOffset = 0;
    s->line = 1;
    s->column = 0;
    s->lastLineLen = 0;
    s->lastCharLen = 0;
    s->tokBuf.clear();
    s->tokPos = -1;
    s->tokEnd = 0;
    s->ch = -2;
    s->ErrorCount = 0;
    s->Mode = scanner_GoTokens;
    s->Whitespace = scanner_GoWhitespace;
    s->Position.Offset = 0;
    s->Position.Line = 0;
    s->Position.Column = 0;
    // Filename left untouched by Init
    return s;
}

inline std::int32_t scanner_scan(GoScanner* s) {
    if (s == nullptr) return scanner_EOF;
    std::int32_t ch = scanner_peek(s);
    s->tokPos = -1;
    s->Position.Line = 0;
redo:
    while (ch >= 0 && ch <= 63 && (s->Whitespace & (1ull << static_cast<unsigned>(ch))) != 0) {
        ch = scanner_next(s);
    }
    s->tokBuf.clear();
    s->tokPos = s->srcPos - s->lastCharLen;
    s->Position.Offset = s->srcBufOffset + s->tokPos;
    if (s->column > 0) {
        s->Position.Line = s->line;
        s->Position.Column = s->column;
    } else {
        s->Position.Line = s->line - 1;
        s->Position.Column = s->lastLineLen;
    }
    std::int32_t tok = ch;
    if (scanner_is_ident_rune(s, ch, 0)) {
        if ((s->Mode & scanner_ScanIdents) != 0) {
            tok = scanner_Ident;
            ch = scanner_scan_identifier(s);
        } else {
            ch = scanner_next(s);
        }
    } else if (scanner_is_decimal(ch)) {
        if ((s->Mode & (scanner_ScanInts | scanner_ScanFloats)) != 0) {
            auto r = scanner_scan_number(s, ch, false);
            tok = r.first; ch = r.second;
        } else {
            ch = scanner_next(s);
        }
    } else {
        switch (ch) {
            case scanner_EOF:
                break;
            case '"':
                if ((s->Mode & scanner_ScanStrings) != 0) {
                    scanner_scan_string(s, '"');
                    tok = scanner_String;
                }
                ch = scanner_next(s);
                break;
            case '\'':
                if ((s->Mode & scanner_ScanChars) != 0) {
                    scanner_scan_char(s);
                    tok = scanner_Char;
                }
                ch = scanner_next(s);
                break;
            case '.':
                ch = scanner_next(s);
                if (scanner_is_decimal(ch) && (s->Mode & scanner_ScanFloats) != 0) {
                    auto r = scanner_scan_number(s, ch, true);
                    tok = r.first; ch = r.second;
                }
                break;
            case '/':
                ch = scanner_next(s);
                if ((ch == '/' || ch == '*') && (s->Mode & scanner_ScanComments) != 0) {
                    if ((s->Mode & scanner_SkipComments) != 0) {
                        s->tokPos = -1;
                        ch = scanner_scan_comment(s, ch);
                        goto redo;
                    }
                    ch = scanner_scan_comment(s, ch);
                    tok = scanner_Comment;
                }
                break;
            case '`':
                if ((s->Mode & scanner_ScanRawStrings) != 0) {
                    scanner_scan_raw_string(s);
                    tok = scanner_RawString;
                }
                ch = scanner_next(s);
                break;
            default:
                ch = scanner_next(s);
                break;
        }
    }
    s->tokEnd = s->srcPos - s->lastCharLen;
    s->ch = ch;
    return tok;
}

inline std::string scanner_token_text(GoScanner* s) {
    if (s == nullptr || s->tokPos < 0) return std::string();
    std::int64_t end = s->tokEnd;
    if (end < s->tokPos) end = s->tokPos;
    if (s->tokBuf.empty()) {
        if (end <= s->tokPos) return std::string();
        return std::string(reinterpret_cast<char*>(s->srcBuf + s->tokPos),
                           static_cast<std::size_t>(end - s->tokPos));
    }
    s->tokBuf.append(reinterpret_cast<char*>(s->srcBuf + s->tokPos),
                     static_cast<std::size_t>(end - s->tokPos));
    s->tokPos = end;
    return s->tokBuf;
}

} // namespace gocpp
