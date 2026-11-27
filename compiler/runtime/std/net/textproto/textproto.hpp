#pragma once

// net/textproto: basic mime header and text protocol helpers.
//
// this provides a practical subset used by generated programs: canonical mime
// header keys, trimming, a mime header map type with the usual accessors, and
// a simple dot-reader style helper set can be layered on later. behavior aims
// to match go for common cases.

#include <algorithm>
#include <cstdint>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

namespace gocpp {

using TextprotoMIMEHeader = Map<std::string, Slice<std::string>>;

// TrimString returns s without leading and trailing ascii space, \t, \r, \n.
inline std::string textproto_trim_string(const std::string& s) {
    std::size_t i = 0;
    std::size_t j = s.size();
    while (i < j) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c != ' ' && c != '\t' && c != '\r' && c != '\n') {
            break;
        }
        i += 1;
    }
    while (j > i) {
        const unsigned char c = static_cast<unsigned char>(s[j - 1]);
        if (c != ' ' && c != '\t' && c != '\r' && c != '\n') {
            break;
        }
        j -= 1;
    }
    return s.substr(i, j - i);
}

// TrimBytes returns b without leading and trailing ascii space, \t, \r, \n.
inline Slice<std::uint8_t> textproto_trim_bytes(
    const Slice<std::uint8_t>& b) {
    std::size_t i = 0;
    std::size_t j = b.len;
    auto is_trim = [](std::uint8_t c) {
        return c == ' ' || c == '\t' || c == '\r' || c == '\n';
    };
    while (i < j && is_trim(b[i])) {
        i += 1;
    }
    while (j > i && is_trim(b[j - 1])) {
        j -= 1;
    }
    auto out = std::make_shared<std::vector<std::uint8_t>>();
    out->reserve(j - i);
    for (std::size_t k = i; k < j; k += 1) {
        out->push_back(b[k]);
    }
    return Slice<std::uint8_t>(out, 0, out->size(), out->size());
}

inline bool textproto_valid_header_field_byte(unsigned char c) {
    // go accepts token chars broadly here; keep it permissive enough for
    // practical keys while rejecting controls and separators that break
    // canonicalization expectations.
    return c >= 0x21 && c <= 0x7e && c != ':';
}

// CanonicalMIMEHeaderKey returns the canonical format of the mime header key s.
// common headers use go's canonical spellings.
inline std::string textproto_canonical_mime_header_key(const std::string& s) {
    if (s.empty()) {
        return s;
    }
    // fast check: if already canonical-ish by simple rule, still normalize via
    // table/rule to match common cases.
    static const std::unordered_map<std::string, std::string> common = {
        {"accept", "Accept"},
        {"accept-charset", "Accept-Charset"},
        {"accept-encoding", "Accept-Encoding"},
        {"accept-language", "Accept-Language"},
        {"accept-ranges", "Accept-Ranges"},
        {"cache-control", "Cache-Control"},
        {"cc", "Cc"},
        {"connection", "Connection"},
        {"content-id", "Content-Id"},
        {"content-language", "Content-Language"},
        {"content-length", "Content-Length"},
        {"content-transfer-encoding", "Content-Transfer-Encoding"},
        {"content-type", "Content-Type"},
        {"cookie", "Cookie"},
        {"date", "Date"},
        {"etag", "Etag"},
        {"expires", "Expires"},
        {"from", "From"},
        {"host", "Host"},
        {"if-modified-since", "If-Modified-Since"},
        {"if-none-match", "If-None-Match"},
        {"if-unmodified-since", "If-Unmodified-Since"},
        {"last-modified", "Last-Modified"},
        {"location", "Location"},
        {"mime-version", "Mime-Version"},
        {"pragma", "Pragma"},
        {"proxy-authenticate", "Proxy-Authenticate"},
        {"proxy-authorization", "Proxy-Authorization"},
        {"range", "Range"},
        {"referer", "Referer"},
        {"server", "Server"},
        {"set-cookie", "Set-Cookie"},
        {"subject", "Subject"},
        {"to", "To"},
        {"trailer", "Trailer"},
        {"transfer-encoding", "Transfer-Encoding"},
        {"upgrade", "Upgrade"},
        {"user-agent", "User-Agent"},
        {"vary", "Vary"},
        {"via", "Via"},
        {"www-authenticate", "Www-Authenticate"},
    };
    std::string lower;
    lower.reserve(s.size());
    bool valid = true;
    for (char ch : s) {
        const unsigned char c = static_cast<unsigned char>(ch);
        if (!textproto_valid_header_field_byte(c)) {
            valid = false;
        }
        if (c >= 'A' && c <= 'Z') {
            lower.push_back(static_cast<char>(c - 'A' + 'a'));
        } else {
            lower.push_back(static_cast<char>(c));
        }
    }
    if (valid) {
        auto it = common.find(lower);
        if (it != common.end()) {
            return it->second;
        }
    }
    // generic canonicalization: upper after start or '-', lower after letter.
    std::string out = s;
    bool upper = true;
    for (std::size_t i = 0; i < out.size(); i += 1) {
        unsigned char c = static_cast<unsigned char>(out[i]);
        if (!textproto_valid_header_field_byte(c)) {
            return s;
        }
        if (upper && c >= 'a' && c <= 'z') {
            out[i] = static_cast<char>(c - 'a' + 'A');
        } else if (!upper && c >= 'A' && c <= 'Z') {
            out[i] = static_cast<char>(c - 'A' + 'a');
        }
        upper = (c == '-');
    }
    return out;
}

inline TextprotoMIMEHeader textproto_make_header() {
    return make_map<std::string, Slice<std::string>>();
}

inline void textproto_mimeheader_add(TextprotoMIMEHeader h,
                                     const std::string& key,
                                     const std::string& value) {
    const std::string ck = textproto_canonical_mime_header_key(key);
    Slice<std::string> cur = map_get(h, ck);
    auto out = std::make_shared<std::vector<std::string>>();
    out->reserve(cur.len + 1);
    for (std::size_t i = 0; i < cur.len; i += 1) {
        out->push_back(cur[i]);
    }
    out->push_back(value);
    map_set(h, ck, Slice<std::string>(out, 0, out->size(), out->size()));
}

inline void textproto_mimeheader_set(TextprotoMIMEHeader h,
                                     const std::string& key,
                                     const std::string& value) {
    const std::string ck = textproto_canonical_mime_header_key(key);
    auto out = std::make_shared<std::vector<std::string>>(1, value);
    map_set(h, ck, Slice<std::string>(out, 0, out->size(), out->size()));
}

inline std::string textproto_mimeheader_get(const TextprotoMIMEHeader& h,
                                            const std::string& key) {
    const std::string ck = textproto_canonical_mime_header_key(key);
    Slice<std::string> v = map_get(h, ck);
    if (v.len == 0) {
        return std::string();
    }
    return v[0];
}

inline Slice<std::string> textproto_mimeheader_values(
    const TextprotoMIMEHeader& h, const std::string& key) {
    const std::string ck = textproto_canonical_mime_header_key(key);
    Slice<std::string> v = map_get(h, ck);
    if (v.len == 0) {
        return Slice<std::string>();
    }
    auto out = std::make_shared<std::vector<std::string>>();
    out->reserve(v.len);
    for (std::size_t i = 0; i < v.len; i += 1) {
        out->push_back(v[i]);
    }
    return Slice<std::string>(out, 0, out->size(), out->size());
}

inline void textproto_mimeheader_del(TextprotoMIMEHeader h,
                                     const std::string& key) {
    const std::string ck = textproto_canonical_mime_header_key(key);
    map_delete(h, ck);
}


// ---- reader support (basic subset) ----

struct BufReader;

struct TextprotoReader {
    BufReader* r = nullptr;
};

inline TextprotoReader* textproto_new_reader(BufReader* r) {
    auto* tr = new TextprotoReader();
    tr->r = r;
    return tr;
}

inline std::tuple<std::string, Error> textproto_reader_read_line(
    TextprotoReader* tr) {
    if (tr == nullptr || tr->r == nullptr) {
        return std::make_tuple(std::string(), new_error("textproto: nil reader"));
    }
    // cap line size to avoid unbounded memory growth on malformed/hostile input.
    const std::size_t max_line = 1024 * 1024;
    std::string s;
    s.reserve(128);
    while (true) {
        auto [b, rerr] = bufio_reader_read_byte(tr->r);
        if (!rerr.nil) {
            if (s.empty()) {
                return std::make_tuple(std::string(), rerr);
            }
            // partial line before eof/error: return what we got with err
            if (!s.empty() && s.back() == '\r') s.pop_back();
            return std::make_tuple(s, rerr);
        }
        if (b == '\n') {
            break;
        }
        if (s.size() >= max_line) {
            return std::make_tuple(std::string(),
                                   new_error("textproto: line too long"));
        }
        s.push_back(static_cast<char>(b));
    }
    if (!s.empty() && s.back() == '\r') {
        s.pop_back();
    }
    return std::make_tuple(s, Error{});
}

inline std::tuple<std::string, Error> textproto_reader_read_continued_line(
    TextprotoReader* tr) {
    auto [line, err] = textproto_reader_read_line(tr);
    if (!err.nil && line.empty()) {
        return std::make_tuple(std::string(), err);
    }
    while (!line.empty()) {
        char c = line.back();
        if (c != ' ' && c != '\t') break;
        line.pop_back();
    }
    if (line.empty()) {
        return std::make_tuple(line, err);
    }
    std::string out = line;
    while (true) {
        auto [peek, perr] = bufio_reader_peek(tr->r, 1);
        if (perr.nil && peek.len > 0) {
            std::uint8_t c = peek[0];
            if (c == ' ' || c == '\t') {
                auto [cont, cerr] = textproto_reader_read_line(tr);
                if (!cont.empty()) {
                    std::size_t i = 0;
                    while (i < cont.size() && (cont[i] == ' ' || cont[i] == '\t')) i++;
                    std::string val = cont.substr(i);
                    while (!val.empty()) {
                        char ch = val.back();
                        if (ch != ' ' && ch != '\t') break;
                        val.pop_back();
                    }
                    out += " " + val;
                }
                if (!cerr.nil) {
                    if (cerr.msg == "EOF" || cerr.ident == -1) {
                        return std::make_tuple(out, Error{});
                    }
                    return std::make_tuple(out, cerr);
                }
                continue;
            }
        } else if (!perr.nil) {
            if (perr.msg == "EOF" || perr.ident == -1) {
                break;
            }
            break;
        }
        break;
    }
    return std::make_tuple(out, err.nil ? Error{} : err);
}

inline std::tuple<TextprotoMIMEHeader, Error> textproto_reader_read_mime_header(
    TextprotoReader* tr) {
    TextprotoMIMEHeader h = make_map<std::string, Slice<std::string>>();
    if (tr == nullptr || tr->r == nullptr) {
        return std::make_tuple(h, new_error("textproto: nil reader"));
    }
    std::string last_key;
    while (true) {
        auto [line, err] = textproto_reader_read_line(tr);
        if (!err.nil && line.empty()) {
            if (err.msg == "EOF" || err.ident == -1) {
                return std::make_tuple(h, io_err_unexpected_eof());
            }
            return std::make_tuple(h, err);
        }
        if (line.empty()) {
            return std::make_tuple(h, Error{});
        }
        if (!line.empty() && (line[0] == ' ' || line[0] == '\t')) {
            if (!last_key.empty()) {
                std::size_t i = 0;
                while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) i++;
                std::size_t j = line.size();
                while (j > i && (line[j-1] == ' ' || line[j-1] == '\t')) j--;
                std::string val = line.substr(i, j - i);
                Slice<std::string> cur = map_get(h, last_key);
                if (cur.len > 0) {
                    auto outv = std::make_shared<std::vector<std::string>>();
                    for (std::size_t k = 0; k < cur.len; k++) outv->push_back(cur[k]);
                    (*outv)[outv->size() - 1] += " " + val;
                    std::size_t n = outv->size();
                    map_set(h, last_key, Slice<std::string>(outv, 0, n, n));
                } else {
                    textproto_mimeheader_add(h, last_key, val);
                }
            }
            if (!err.nil) {
                if (err.msg == "EOF" || err.ident == -1) {
                    return std::make_tuple(h, io_err_unexpected_eof());
                }
                return std::make_tuple(h, err);
            }
            continue;
        }
        std::size_t colon = line.find(':');
        if (colon == std::string::npos) {
            return std::make_tuple(h, new_error("malformed MIME header line: " + line));
        }
        std::string key = line.substr(0, colon);
        std::string value = line.substr(colon + 1);
        while (!value.empty() && (value[0] == ' ' || value[0] == '\t')) {
            value.erase(value.begin());
        }
        while (!value.empty()) {
            char c = value.back();
            if (c != ' ' && c != '\t' && c != '\r') break;
            value.pop_back();
        }
        key = textproto_canonical_mime_header_key(key);
        textproto_mimeheader_add(h, key, value);
        last_key = key;
        if (!err.nil) {
            if (err.msg == "EOF" || err.ident == -1) {
                return std::make_tuple(h, io_err_unexpected_eof());
            }
            return std::make_tuple(h, err);
        }
    }
}

// alias for emitted method name
inline std::tuple<TextprotoMIMEHeader, Error> textproto_reader_read_m_i_m_e_header(
    TextprotoReader* tr) {
    return textproto_reader_read_mime_header(tr);
}

// ---- writer support (basic subset) ----

struct TextprotoWriter {
    BufWriter* W = nullptr;
};

inline TextprotoWriter* textproto_new_writer(BufWriter* w) {
    auto* tw = new TextprotoWriter();
    tw->W = w;
    return tw;
}

inline BufWriter* textproto_writer_w(TextprotoWriter* tw) {
    return tw == nullptr ? nullptr : tw->W;
}

inline BufWriter* textproto_writer_w_checked(TextprotoWriter* tw) {
    if (tw == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil pointer dereference"));
    }
    return tw->W;
}

template <typename... Args>
inline Error textproto_writer_printf_line(TextprotoWriter* tw,
                                          const std::string& format,
                                          const Args&... args) {
    if (tw == nullptr || tw->W == nullptr) {
        return new_error("textproto: nil writer");
    }
    const std::string text = sprintf(format, args...);
    auto [n1, err1] = bufio_writer_write_string(tw->W, text);
    (void)n1;
    if (!err1.nil) {
        return err1;
    }
    auto [n2, err2] = bufio_writer_write_string(tw->W, std::string("\r\n"));
    (void)n2;
    if (!err2.nil) {
        return err2;
    }
    return bufio_writer_flush(tw->W);
}

} // namespace gocpp
