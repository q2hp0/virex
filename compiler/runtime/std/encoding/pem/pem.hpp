#pragma once

#include <algorithm>
#include <cstdint>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace gocpp {

struct GoPemBlock {
    std::string Type;
    Map<std::string, std::string> Headers;
    Slice<std::uint8_t> Bytes;
};

inline bool pem_is_space(unsigned char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' ||
           c == '\v' || c == '\f';
}

inline std::string pem_trim_space(const std::string& s) {
    std::size_t i = 0;
    while (i < s.size() && pem_is_space(static_cast<unsigned char>(s[i]))) i++;
    std::size_t j = s.size();
    while (j > i && pem_is_space(static_cast<unsigned char>(s[j - 1]))) j--;
    return s.substr(i, j - i);
}

inline std::string pem_bytes_to_string(const Slice<std::uint8_t>& b) {
    std::string out;
    out.resize(b.len);
    for (std::size_t i = 0; i < b.len; i++) {
        out[i] = static_cast<char>(b[i]);
    }
    return out;
}

inline Slice<std::uint8_t> pem_string_to_bytes(const std::string& s) {
    auto buf = std::make_shared<std::vector<std::uint8_t>>(s.size());
    for (std::size_t i = 0; i < s.size(); i++) {
        (*buf)[i] = static_cast<std::uint8_t>(s[i]);
    }
    return Slice<std::uint8_t>(buf, 0, s.size(), s.size());
}

inline Slice<std::uint8_t> pem_subslice(const Slice<std::uint8_t>& b,
                                        std::size_t start, std::size_t end) {
    if (start > end) start = end;
    if (end > b.len) end = b.len;
    if (start > b.len) start = b.len;
    if (b.buf == nullptr) {
        return Slice<std::uint8_t>(nullptr, 0, 0, 0);
    }
    return Slice<std::uint8_t>(b.buf, b.off + start, end - start, b.cap >= start ? b.cap - start : 0);
}

inline void pem_append_string(std::string& out, const std::string& s) {
    out += s;
}

inline void pem_append_bytes(std::string& out, const Slice<std::uint8_t>& b) {
    for (std::size_t i = 0; i < b.len; i++) {
        out += static_cast<char>(b[i]);
    }
}

inline Slice<std::uint8_t> pem_encode_to_memory(GoPemBlock* b) {
    if (b == nullptr) {
        return Slice<std::uint8_t>(nullptr, 0, 0, 0);
    }
    std::string out;
    out += "-----BEGIN ";
    out += b->Type;
    out += "-----\n";

    // headers: collect and sort for deterministic output.
    std::vector<std::string> keys;
    if (b->Headers.data) {
        keys.reserve(b->Headers.data->size());
        for (const auto& kv : *b->Headers.data) {
            keys.push_back(kv.first);
        }
        std::sort(keys.begin(), keys.end());
    }
    if (!keys.empty()) {
        for (const auto& k : keys) {
            out += k;
            out += ": ";
            out += map_get(b->Headers, k);
            out += "\n";
        }
        out += "\n";
    }

    // base64 body, 64 chars per line.
    std::string b64 = base64_encode_to_string(base64_std_encoding(), b->Bytes);
    for (std::size_t i = 0; i < b64.size(); i += 64) {
        std::size_t n = b64.size() - i;
        if (n > 64) n = 64;
        out.append(b64, i, n);
        out += "\n";
    }

    out += "-----END ";
    out += b->Type;
    out += "-----\n";
    return pem_string_to_bytes(out);
}

inline std::tuple<GoPemBlock*, Slice<std::uint8_t>> pem_decode(
    const Slice<std::uint8_t>& data) {
    const std::string s = pem_bytes_to_string(data);
    const std::string begin = "-----BEGIN ";
    const std::string dashes = "-----";
    std::size_t p = s.find(begin);
    if (p == std::string::npos) {
        return std::make_tuple(nullptr, data);
    }
    std::size_t type_start = p + begin.size();
    std::size_t type_end = s.find(dashes, type_start);
    if (type_end == std::string::npos) {
        return std::make_tuple(nullptr, data);
    }
    std::string type = s.substr(type_start, type_end - type_start);
    // line ending after begin line
    std::size_t line_end = s.find('\n', type_end + dashes.size());
    if (line_end == std::string::npos) {
        return std::make_tuple(nullptr, data);
    }
    std::size_t body_start = line_end + 1;
    const std::string end_marker = "-----END " + type + "-----";
    std::size_t end_pos = s.find(end_marker, body_start);
    if (end_pos == std::string::npos) {
        // try generic end marker
        std::size_t alt = s.find("-----END ", body_start);
        if (alt == std::string::npos) {
            return std::make_tuple(nullptr, data);
        }
        end_pos = alt;
        std::size_t alt_end = s.find(dashes, alt + 9);
        if (alt_end == std::string::npos) {
            return std::make_tuple(nullptr, data);
        }
    }

    // parse headers until blank line or base64 start
    auto* block = new GoPemBlock();
    block->Type = type;
    block->Headers = make_map<std::string, std::string>();
    std::size_t cur = body_start;
    while (cur < end_pos) {
        std::size_t nl = s.find('\n', cur);
        if (nl == std::string::npos || nl > end_pos) nl = end_pos;
        std::string line = s.substr(cur, nl - cur);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        cur = (nl < end_pos) ? nl + 1 : end_pos;
        if (line.empty()) {
            // blank line: end of headers
            break;
        }
        std::size_t colon = line.find(':');
        if (colon == std::string::npos) {
            // no header separator: treat as start of base64 (put line back conceptually)
            cur -= (line.size() + 1);
            if (cur < body_start) cur = body_start;
            break;
        }
        std::string key = pem_trim_space(line.substr(0, colon));
        std::string val = line.substr(colon + 1);
        // trim leading space/tab from value
        std::size_t vs = 0;
        while (vs < val.size() && (val[vs] == ' ' || val[vs] == '\t')) vs++;
        val = val.substr(vs);
        while (!val.empty() && (val.back() == ' ' || val.back() == '\t' || val.back() == '\r')) val.pop_back();
        if (!key.empty()) {
            map_set(block->Headers, key, val);
        }
    }

    // base64 body is from cur to end_pos
    std::string b64;
    for (std::size_t i = cur; i < end_pos; i++) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') continue;
        b64 += static_cast<char>(c);
    }
    auto decoded = base64_decode_string(base64_std_encoding(), b64);
    if (!std::get<1>(decoded).is_nil()) {
        delete block;
        return std::make_tuple(nullptr, data);
    }
    block->Bytes = std::get<0>(decoded);

    // rest is after end marker line
    std::size_t after_end = s.find('\n', end_pos);
    if (after_end == std::string::npos) after_end = s.size();
    else after_end += 1;
    if (after_end > data.len) after_end = data.len;
    Slice<std::uint8_t> rest = pem_subslice(data, after_end, data.len);
    return std::make_tuple(block, rest);
}

template <typename W>
inline Error pem_encode(W* out, GoPemBlock* b) {
    Slice<std::uint8_t> data = pem_encode_to_memory(b);
    if (data.len == 0) {
        return Error();
    }
    auto r = io_write_raw(out,
                          data.buf ? static_cast<const void*>(data.buf->data() + data.off) : nullptr,
                          data.len);
    return std::get<1>(r);
}

inline Error pem_encode(const IoWriteFn& out, GoPemBlock* b) {
    Slice<std::uint8_t> data = pem_encode_to_memory(b);
    if (data.len == 0) {
        return Error();
    }
    auto r = out(data.buf ? static_cast<const void*>(data.buf->data() + data.off) : nullptr,
                 data.len);
    return std::get<1>(r);
}

} // namespace gocpp
