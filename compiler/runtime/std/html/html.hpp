#pragma once

#include <string>

namespace gocpp {

inline std::string html_escape_string(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) {
        switch (c) {
            case '&': out += "&amp;"; break;
            case '\'': out += "&#39;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&#34;"; break;
            default: out += static_cast<char>(c); break;
        }
    }
    return out;
}

inline std::string html_unescape_string(const std::string& s) {
    // minimal unescape for common entities; good enough for typical usage.
    std::string out;
    out.reserve(s.size());
    for (std::size_t i = 0; i < s.size();) {
        if (s[i] != '&') {
            out += s[i++];
            continue;
        }
        std::size_t semi = s.find(';', i + 1);
        if (semi == std::string::npos) {
            out += s[i++];
            continue;
        }
        std::string ent = s.substr(i + 1, semi - i - 1);
        if (ent == "amp") { out += '&'; i = semi + 1; continue; }
        if (ent == "lt") { out += '<'; i = semi + 1; continue; }
        if (ent == "gt") { out += '>'; i = semi + 1; continue; }
        if (ent == "quot" || ent == "#34") { out += '"'; i = semi + 1; continue; }
        if (ent == "apos" || ent == "#39") { out += '\''; i = semi + 1; continue; }
        if (!ent.empty() && ent[0] == '#') {
            bool hex = ent.size() > 1 && (ent[1] == 'x' || ent[1] == 'X');
            char* end = nullptr;
            long val = 0;
            if (hex) {
                val = std::strtol(ent.c_str() + 2, &end, 16);
            } else {
                val = std::strtol(ent.c_str() + 1, &end, 10);
            }
            if (end && *end == '\0' && val >= 0 && val <= 0x10FFFF) {
                // emit UTF-8 for rune value
                unsigned int cp = static_cast<unsigned int>(val);
                if (cp <= 0x7F) {
                    out += static_cast<char>(cp);
                } else if (cp <= 0x7FF) {
                    out += static_cast<char>(0xC0 | (cp >> 6));
                    out += static_cast<char>(0x80 | (cp & 0x3F));
                } else if (cp <= 0xFFFF) {
                    out += static_cast<char>(0xE0 | (cp >> 12));
                    out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
                    out += static_cast<char>(0x80 | (cp & 0x3F));
                } else {
                    out += static_cast<char>(0xF0 | (cp >> 18));
                    out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
                    out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
                    out += static_cast<char>(0x80 | (cp & 0x3F));
                }
                i = semi + 1;
                continue;
            }
        }
        // unknown entity: keep as-is
        out += '&';
        out += ent;
        out += ';';
        i = semi + 1;
    }
    return out;
}

} // namespace gocpp
