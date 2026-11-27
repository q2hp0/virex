#pragma once

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <mutex>
#include <sstream>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

namespace gocpp {

inline Error mime_err_invalid_media_parameter() {
    Error e;
    e.nil = false;
    e.msg = "mime: invalid media parameter";
    e.ident = -32;
    return e;
}

inline bool mime_is_tspecial(unsigned char c) {
    return std::string("()<>@,;:\\\"/[]?=").find((char)c) != std::string::npos;
}

inline bool mime_is_token_char(unsigned char c) {
    return c > 0x20 && c < 0x7f && !mime_is_tspecial(c);
}

inline bool mime_is_token(const std::string& s) {
    if (s.empty()) return false;
    for (unsigned char c : s) {
        if (!mime_is_token_char(c)) return false;
    }
    return true;
}

inline bool mime_is_not_token_char(unsigned char c) {
    return !mime_is_token_char(c);
}

inline bool mime_is_space_char(unsigned char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f';
}

inline std::string mime_to_lower_ascii(std::string s) {
    for (char& c : s) {
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
    }
    return s;
}

inline std::string mime_trim_space(const std::string& s) {
    std::size_t i = 0;
    while (i < s.size() && mime_is_space_char((unsigned char)s[i])) ++i;
    std::size_t j = s.size();
    while (j > i && mime_is_space_char((unsigned char)s[j - 1])) --j;
    return s.substr(i, j - i);
}

inline std::string mime_trim_left_space(const std::string& s) {
    std::size_t i = 0;
    while (i < s.size() && mime_is_space_char((unsigned char)s[i])) ++i;
    return s.substr(i);
}

inline std::pair<std::string, std::string> mime_consume_token(const std::string& v) {
    std::size_t i = 0;
    while (i < v.size() && !mime_is_not_token_char((unsigned char)v[i])) ++i;
    if (i == 0) return std::make_pair(std::string(""), v);
    return std::make_pair(v.substr(0, i), v.substr(i));
}

inline std::pair<std::string, std::string> mime_consume_value(const std::string& v) {
    if (v.empty()) return std::make_pair(std::string(""), std::string(""));
    if (v[0] != '"') return mime_consume_token(v);
    std::string out;
    for (std::size_t i = 1; i < v.size(); ++i) {
        unsigned char r = (unsigned char)v[i];
        if (r == '"') {
            return std::make_pair(out, v.substr(i + 1));
        }
        if (r == '\\' && i + 1 < v.size() && mime_is_tspecial((unsigned char)v[i + 1])) {
            out.push_back(v[i + 1]);
            ++i;
            continue;
        }
        if (r == '\r' || r == '\n') {
            return std::make_pair(std::string(""), v);
        }
        out.push_back((char)r);
    }
    return std::make_pair(std::string(""), v);
}

inline std::tuple<std::string, std::string, std::string> mime_consume_media_param(const std::string& v) {
    std::string rest = mime_trim_left_space(v);
    if (rest.empty() || rest[0] != ';') {
        return std::make_tuple(std::string(""), std::string(""), v);
    }
    rest = mime_trim_left_space(rest.substr(1));
    auto tk = mime_consume_token(rest);
    std::string param = mime_to_lower_ascii(tk.first);
    rest = tk.second;
    if (param.empty()) {
        return std::make_tuple(std::string(""), std::string(""), v);
    }
    rest = mime_trim_left_space(rest);
    if (rest.empty() || rest[0] != '=') {
        return std::make_tuple(std::string(""), std::string(""), v);
    }
    rest = mime_trim_left_space(rest.substr(1));
    auto val = mime_consume_value(rest);
    if (val.first.empty() && val.second == rest) {
        return std::make_tuple(std::string(""), std::string(""), v);
    }
    return std::make_tuple(param, val.first, val.second);
}

inline Error mime_check_media_type_disposition(const std::string& s) {
    auto tk1 = mime_consume_token(s);
    if (tk1.first.empty()) return new_error(std::string("mime: no media type"));
    std::string rest = tk1.second;
    if (rest.empty()) return Error{};
    if (rest[0] != '/') return new_error(std::string("mime: expected slash after first token"));
    auto tk2 = mime_consume_token(rest.substr(1));
    if (tk2.first.empty()) return new_error(std::string("mime: expected token after slash"));
    if (!tk2.second.empty()) return new_error(std::string("mime: unexpected content after media subtype"));
    return Error{};
}

inline bool mime_ishex(unsigned char c) {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

inline unsigned char mime_unhex(unsigned char c) {
    if (c >= '0' && c <= '9') return (unsigned char)(c - '0');
    if (c >= 'a' && c <= 'f') return (unsigned char)(c - 'a' + 10);
    return (unsigned char)(c - 'A' + 10);
}

inline std::pair<std::string, bool> mime_percent_hex_unescape(const std::string& s) {
    std::size_t percents = 0;
    for (std::size_t i = 0; i < s.size();) {
        if (s[i] != '%') { ++i; continue; }
        ++percents;
        if (i + 2 >= s.size() || !mime_ishex((unsigned char)s[i + 1]) || !mime_ishex((unsigned char)s[i + 2])) {
            return std::make_pair(std::string(""), false);
        }
        i += 3;
    }
    if (percents == 0) return std::make_pair(s, true);
    std::string out;
    out.resize(s.size() - 2 * percents);
    std::size_t j = 0;
    for (std::size_t i = 0; i < s.size();) {
        if (s[i] == '%') {
            out[j++] = (char)((mime_unhex((unsigned char)s[i + 1]) << 4) | mime_unhex((unsigned char)s[i + 2]));
            i += 3;
        } else {
            out[j++] = s[i++];
        }
    }
    return std::make_pair(out, true);
}

inline std::pair<std::string, bool> mime_decode2231(const std::string& v) {
    std::size_t p1 = v.find('\'');
    if (p1 == std::string::npos) return std::make_pair(std::string(""), false);
    std::size_t p2 = v.find('\'', p1 + 1);
    if (p2 == std::string::npos) return std::make_pair(std::string(""), false);
    std::string charset = mime_to_lower_ascii(v.substr(0, p1));
    // lang = v.substr(p1+1, p2-p1-1) ignored
    std::string rest = v.substr(p2 + 1);
    if (charset.empty()) return std::make_pair(std::string(""), false);
    if (charset != "us-ascii" && charset != "utf-8") return std::make_pair(std::string(""), false);
    return mime_percent_hex_unescape(rest);
}

inline std::tuple<std::string, Map<std::string, std::string>, Error> mime_parse_media_type(const std::string& v) {
    std::size_t semi = v.find(';');
    std::string base = semi == std::string::npos ? v : v.substr(0, semi);
    std::string mediatype = mime_to_lower_ascii(mime_trim_space(base));
    Error chk = mime_check_media_type_disposition(mediatype);
    if (!chk.nil) {
        return std::make_tuple(std::string(""), Map<std::string, std::string>{}, chk);
    }
    Map<std::string, std::string> params = make_map<std::string, std::string>();
    // continuation support: baseName -> (key -> value)
    std::unordered_map<std::string, std::unordered_map<std::string, std::string>> continuation;
    bool has_cont = false;

    std::string rest = semi == std::string::npos ? std::string("") : v.substr(semi);
    while (!rest.empty()) {
        std::string trimmed = mime_trim_left_space(rest);
        if (trimmed.empty()) break;
        auto p = mime_consume_media_param(trimmed);
        std::string key = std::get<0>(p);
        std::string value = std::get<1>(p);
        std::string nxt = std::get<2>(p);
        if (key.empty()) {
            std::string tr = mime_trim_space(nxt);
            if (tr == ";") {
                break;
            }
            return std::make_tuple(mediatype, Map<std::string, std::string>{}, mime_err_invalid_media_parameter());
        }
        std::size_t star = key.find('*');
        if (star != std::string::npos) {
            std::string baseName = key.substr(0, star);
            continuation[baseName][key] = value;
            has_cont = true;
        } else {
            if (map_has(params, key)) {
                if (map_get(params, key) != value) {
                    return std::make_tuple(std::string(""), Map<std::string, std::string>{}, new_error(std::string("mime: duplicate parameter name")));
                }
            } else {
                map_set(params, key, value);
            }
        }
        rest = nxt;
    }

    if (has_cont) {
        std::vector<std::string> bnames;
        bnames.reserve(continuation.size());
        for (auto& kv : continuation) bnames.push_back(kv.first);
        std::sort(bnames.begin(), bnames.end());
        for (const auto& baseName : bnames) {
            auto& pieceMap = continuation[baseName];
            std::string single = baseName + "*";
            auto it = pieceMap.find(single);
            if (it != pieceMap.end()) {
                auto dec = mime_decode2231(it->second);
                if (dec.second) map_set(params, baseName, dec.first);
                continue;
            }
            std::string buf;
            bool valid = false;
            for (int n = 0;; ++n) {
                std::string simplePart = baseName + "*" + std::to_string(n);
                auto it2 = pieceMap.find(simplePart);
                if (it2 != pieceMap.end()) {
                    valid = true;
                    buf += it2->second;
                    continue;
                }
                std::string encodedPart = simplePart + "*";
                auto it3 = pieceMap.find(encodedPart);
                if (it3 == pieceMap.end()) break;
                valid = true;
                if (n == 0) {
                    auto dec = mime_decode2231(it3->second);
                    if (dec.second) buf += dec.first;
                } else {
                    auto dec = mime_percent_hex_unescape(it3->second);
                    if (dec.second) buf += dec.first;
                }
            }
            if (valid) map_set(params, baseName, buf);
        }
    }

    return std::make_tuple(mediatype, params, Error{});
}

inline bool mime_needs_param_value_encoding(const std::string& value) {
    for (unsigned char ch : value) {
        if (ch <= ' ' || ch >= 0x7F || ch == '*' || ch == '\'' || ch == '%' || mime_is_tspecial(ch)) {
            return true;
        }
    }
    return false;
}

inline std::string mime_format_media_type(const std::string& t, const Map<std::string, std::string>& param) {
    std::string out;
    std::size_t slash = t.find('/');
    if (slash == std::string::npos) {
        if (!mime_is_token(t)) return "";
        out += mime_to_lower_ascii(t);
    } else {
        std::string major = t.substr(0, slash);
        std::string sub = t.substr(slash + 1);
        if (!mime_is_token(major) || !mime_is_token(sub)) return "";
        out += mime_to_lower_ascii(major);
        out.push_back('/');
        out += mime_to_lower_ascii(sub);
    }
    const char* upperhex = "0123456789ABCDEF";
    std::vector<std::string> attrs = map_sorted_keys(param);
    for (const auto& attribute : attrs) {
        std::string value = map_get(param, attribute);
        out += "; ";
        if (!mime_is_token(attribute)) return "";
        out += mime_to_lower_ascii(attribute);
        bool needEnc = mime_needs_param_value_encoding(value);
        if (needEnc) out.push_back('*');
        out.push_back('=');
        if (needEnc) {
            out += "utf-8''";
            for (unsigned char ch : value) {
                if (ch <= ' ' || ch >= 0x7F || ch == '*' || ch == '\'' || ch == '%' || mime_is_tspecial(ch)) {
                    out.push_back('%');
                    out.push_back(upperhex[ch >> 4]);
                    out.push_back(upperhex[ch & 0x0F]);
                } else {
                    out.push_back((char)ch);
                }
            }
            continue;
        }
        if (mime_is_token(value)) {
            out += value;
            continue;
        }
        out.push_back('"');
        for (unsigned char ch : value) {
            if (ch == '"' || ch == '\\') out.push_back('\\');
            out.push_back((char)ch);
        }
        out.push_back('"');
    }
    return out;
}

// --- type/extension registry ---

struct MimeRegistry {
    bool inited = false;
    std::unordered_map<std::string, std::string> types;      // ext -> mime type (case-sensitive entries)
    std::unordered_map<std::string, std::string> typesLower; // lower ext -> mime type
    std::unordered_map<std::string, std::vector<std::string>> extsByType; // justType -> extensions (lower, dotted)
};

inline MimeRegistry& mime_registry() {
    static MimeRegistry reg;
    return reg;
}

inline std::string mime_just_type(const std::string& v) {
    auto [mt, params, err] = mime_parse_media_type(v);
    (void)params;
    if (!err.nil) return "";
    return mt;
}

inline std::string mime_normalize_mime_type(const std::string& typ) {
    auto [just, params, err] = mime_parse_media_type(typ);
    if (!err.nil) return typ;
    if (typ.rfind("text/", 0) == 0 && !map_has(params, "charset")) {
        map_set(params, "charset", std::string("utf-8"));
        std::string formatted = mime_format_media_type(just, params);
        if (!formatted.empty()) return formatted;
    }
    return typ;
}

inline void mime_register_extension(MimeRegistry& reg, const std::string& ext, const std::string& typ) {
    if (ext.empty() || ext[0] != '.') return;
    std::string mimeType = mime_normalize_mime_type(typ);
    std::string just = mime_just_type(mimeType);
    if (just.empty()) return;
    std::string extLower = mime_to_lower_ascii(ext);
    // do not overwrite an existing extension mapping (first wins, like Go)
    if (reg.typesLower.find(extLower) != reg.typesLower.end()) {
        return;
    }
    reg.types[ext] = mimeType;
    reg.typesLower[extLower] = mimeType;
    auto& exts = reg.extsByType[just];
    if (std::find(exts.begin(), exts.end(), extLower) == exts.end()) exts.push_back(extLower);
}

inline bool mime_load_globs_file(MimeRegistry& reg, const std::string& filename) {
    std::ifstream in(filename);
    if (!in.is_open()) return false;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        // format: weight:mimetype:glob[:morefields...]
        std::vector<std::string> fields;
        std::size_t start = 0;
        while (start <= line.size()) {
            std::size_t pos = line.find(':', start);
            if (pos == std::string::npos) {
                fields.push_back(line.substr(start));
                break;
            }
            fields.push_back(line.substr(start, pos - start));
            start = pos + 1;
        }
        if (fields.size() < 3 || fields[0].empty() || fields[2].size() < 3) continue;
        if (fields[0][0] == '#' || fields[2][0] != '*' || fields[2][1] != '.') continue;
        std::string extension = fields[2].substr(1); // keep leading dot
        if (extension.find_first_of("?*[") != std::string::npos) continue;
        std::string extLower = mime_to_lower_ascii(extension);
        if (reg.typesLower.find(extLower) != reg.typesLower.end()) continue;
        mime_register_extension(reg, extension, fields[1]);
    }
    return true;
}

inline void mime_load_mime_file(MimeRegistry& reg, const std::string& filename) {
    std::ifstream in(filename);
    if (!in.is_open()) return;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream iss(line);
        std::string mimeType;
        if (!(iss >> mimeType)) continue;
        if (mimeType.empty() || mimeType[0] == '#') continue;
        std::string ext;
        while (iss >> ext) {
            if (ext.empty()) continue;
            if (ext[0] == '#') break;
            std::string dotted = ext[0] == '.' ? ext : ("." + ext);
            mime_register_extension(reg, dotted, mimeType);
        }
    }
}

inline void mime_init_builtin_locked(MimeRegistry& reg) {
    static const std::vector<std::pair<std::string, std::string>> builtin = {
        {".avif", "image/avif"},
        {".css",  "text/css; charset=utf-8"},
        {".gif",  "image/gif"},
        {".htm",  "text/html; charset=utf-8"},
        {".html", "text/html; charset=utf-8"},
        {".jpeg", "image/jpeg"},
        {".jpg",  "image/jpeg"},
        {".js",   "text/javascript; charset=utf-8"},
        {".json", "application/json"},
        {".mjs",  "text/javascript; charset=utf-8"},
        {".pdf",  "application/pdf"},
        {".png",  "image/png"},
        {".svg",  "image/svg+xml"},
        {".wasm", "application/wasm"},
        {".webp", "image/webp"},
        {".xml",  "text/xml; charset=utf-8"},
    };
    reg.types.clear();
    reg.typesLower.clear();
    reg.extsByType.clear();
    for (auto& kv : builtin) {
        std::string extLower = mime_to_lower_ascii(kv.first);
        reg.types[kv.first] = kv.second;
        reg.typesLower[extLower] = kv.second;
        std::string just = mime_just_type(kv.second);
        if (!just.empty()) {
            auto& exts = reg.extsByType[just];
            if (std::find(exts.begin(), exts.end(), extLower) == exts.end()) exts.push_back(extLower);
        }
    }

    // try system mime databases like go on unix
    static const std::vector<std::string> globs = {
        "/usr/local/share/mime/globs2",
        "/usr/share/mime/globs2",
    };
    bool loaded_globs = false;
    for (auto& g : globs) {
        if (mime_load_globs_file(reg, g)) { loaded_globs = true; break; }
    }
    if (!loaded_globs) {
        static const std::vector<std::string> files = {
            "/etc/mime.types",
            "/etc/apache2/mime.types",
            "/etc/apache/mime.types",
            "/etc/httpd/conf/mime.types",
        };
        for (auto& f : files) mime_load_mime_file(reg, f);
    }
    reg.inited = true;
}

inline void mime_ensure_init() {
    auto& reg = mime_registry();
    if (reg.inited) return;
    // single-threaded generated programs; no lock needed, but keep simple.
    mime_init_builtin_locked(reg);
}

inline std::string mime_type_by_extension(const std::string& ext) {
    mime_ensure_init();
    auto& reg = mime_registry();
    auto it = reg.types.find(ext);
    if (it != reg.types.end()) return it->second;
    std::string lower = mime_to_lower_ascii(ext);
    auto it2 = reg.typesLower.find(lower);
    if (it2 != reg.typesLower.end()) return it2->second;
    return "";
}

inline std::tuple<Slice<std::string>, Error> mime_extensions_by_type(const std::string& typ) {
    auto [just, params, err] = mime_parse_media_type(typ);
    (void)params;
    if (!err.nil) {
        return std::make_tuple(Slice<std::string>{}, err);
    }
    mime_ensure_init();
    auto& reg = mime_registry();
    auto it = reg.extsByType.find(just);
    if (it == reg.extsByType.end()) {
        return std::make_tuple(Slice<std::string>{}, Error{});
    }
    std::vector<std::string> v = it->second;
    std::sort(v.begin(), v.end());
    auto out = std::make_shared<std::vector<std::string>>(std::move(v));
    return std::make_tuple(Slice<std::string>(out, 0, out->size(), out->size()), Error{});
}

inline Error mime_add_extension_type(const std::string& ext, const std::string& typ) {
    if (ext.empty() || ext[0] != '.') {
        return new_error(std::string("mime: extension \"") + ext + "\" missing leading dot");
    }
    mime_ensure_init();
    auto [just, params, err] = mime_parse_media_type(typ);
    if (!err.nil) return err;
    std::string mimeType = typ;
    if (typ.rfind("text/", 0) == 0) {
        if (!map_has(params, "charset")) {
            map_set(params, "charset", std::string("utf-8"));
            std::string formatted = mime_format_media_type(just, params);
            if (!formatted.empty()) mimeType = formatted;
        }
    }
    auto& reg = mime_registry();
    std::string extLower = mime_to_lower_ascii(ext);
    reg.types[ext] = mimeType;
    reg.typesLower[extLower] = mimeType;
    auto& exts = reg.extsByType[just];
    if (std::find(exts.begin(), exts.end(), extLower) == exts.end()) {
        exts.push_back(extLower);
    }
    return Error{};
}

} // namespace gocpp
