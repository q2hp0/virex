#include "stdlib/native/http/http_native.h"

#include "common/error.h"
#include "gc/heap/heap.h"
#include "stdlib/native/http/url.h"
#include "stdlib/native/net/net_native.h"

#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <cstdint>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace virex {

namespace {

constexpr std::size_t body_limit = 64 * 1024 * 1024;
constexpr std::size_t header_limit = 256 * 1024;
constexpr int default_timeout_ms = 15000;
constexpr int max_redirects = 5;

std::string want_text(native_context& ctx, value v, const char* what) {
    object_header* o = ctx.h.object_of(v);
    if (o == nullptr || o->kind != obj_kind::string) {
        throw vm_error(std::string(what) + " expects a string", ctx.pc);
    }
    return std::string(string_data(o), o->length);
}

value make_text(native_context& ctx, const std::string& text) {
    return make_obj(ctx.h.alloc_string(text.data(), text.size()));
}

std::string lower(std::string text) {
    for (char& c : text) {
        if (c >= 'A' && c <= 'Z') {
            c = static_cast<char>(c - 'A' + 'a');
        }
    }
    return text;
}

std::string trim(const std::string& text) {
    std::size_t begin = 0;
    std::size_t end = text.size();
    while (begin < end &&
           (text[begin] == ' ' || text[begin] == '\t' ||
            text[begin] == '\r' || text[begin] == '\n')) {
        ++begin;
    }
    while (end > begin &&
           (text[end - 1] == ' ' || text[end - 1] == '\t' ||
            text[end - 1] == '\r' || text[end - 1] == '\n')) {
        --end;
    }
    return text.substr(begin, end - begin);
}

bool starts_with_ci(const std::string& text, const char* prefix) {
    const std::size_t n = std::strlen(prefix);
    if (text.size() < n) {
        return false;
    }
    for (std::size_t i = 0; i < n; ++i) {
        const char a = text[i];
        const char b = prefix[i];
        const char al = (a >= 'A' && a <= 'Z') ? a - 'A' + 'a' : a;
        const char bl = (b >= 'A' && b <= 'Z') ? b - 'A' + 'a' : b;
        if (al != bl) {
            return false;
        }
    }
    return true;
}

bool valid_header_text(const std::string& text) {
    return text.find('\r') == std::string::npos &&
           text.find('\n') == std::string::npos;
}

httpx::url_parts parse_url(native_context& ctx, const std::string& url,
                           const char* what) {
    httpx::url_parts out;
    std::string error;
    if (!httpx::parse_url(url, out, error)) {
        throw vm_error(std::string(what) + ": " + error, ctx.pc);
    }
    return out;
}

bool recv_more(native_context& ctx, int fd, std::string& out, const char* what) {
    char buffer[8192];
    ssize_t n = -1;
    do {
        n = ::recv(fd, buffer, sizeof(buffer), 0);
    } while (n < 0 && errno == EINTR);
    if (n < 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            throw vm_error(std::string(what) + ": timed out", ctx.pc);
        }
        throw vm_error(std::string(what) + ": " + std::strerror(errno),
                       ctx.pc);
    }
    if (n == 0) {
        return false;
    }
    out.append(buffer, static_cast<std::size_t>(n));
    return true;
}

void send_all(native_context& ctx, int fd, const std::string& data,
              const char* what) {
    std::size_t sent = 0;
    while (sent < data.size()) {
        ssize_t n = -1;
        do {
            n = ::send(fd, data.data() + sent, data.size() - sent,
                       MSG_NOSIGNAL);
        } while (n < 0 && errno == EINTR);
        if (n <= 0) {
            if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
                throw vm_error(std::string(what) + ": send timed out",
                               ctx.pc);
            }
            throw vm_error(std::string(what) + ": connection closed while sending",
                           ctx.pc);
        }
        sent += static_cast<std::size_t>(n);
    }
}

struct response {
    int status = 0;
    std::vector<std::pair<std::string, std::string>> headers;
    std::string body;
};

std::string header_value(const response& r, const std::string& name) {
    const std::string want = lower(name);
    std::string out;
    for (const auto& pair : r.headers) {
        if (pair.first != want) {
            continue;
        }
        if (!out.empty()) {
            out += ", ";
        }
        out += pair.second;
    }
    return out;
}

std::size_t find_header_end(const std::string& raw, std::size_t& skip) {
    const std::size_t crlf = raw.find("\r\n\r\n");
    if (crlf != std::string::npos) {
        skip = 4;
        return crlf;
    }
    const std::size_t lf = raw.find("\n\n");
    if (lf != std::string::npos) {
        skip = 2;
        return lf;
    }
    return std::string::npos;
}

int parse_hex_size(native_context& ctx, const std::string& line,
                   const char* what) {
    std::string digits = line;
    const std::size_t semi = digits.find(';');
    if (semi != std::string::npos) {
        digits.erase(semi);
    }
    digits = trim(digits);
    if (digits.empty()) {
        throw vm_error(std::string(what) + ": empty chunk size", ctx.pc);
    }
    std::uint64_t value = 0;
    for (char c : digits) {
        int digit = -1;
        if (c >= '0' && c <= '9') {
            digit = c - '0';
        } else if (c >= 'a' && c <= 'f') {
            digit = c - 'a' + 10;
        } else if (c >= 'A' && c <= 'F') {
            digit = c - 'A' + 10;
        } else {
            throw vm_error(std::string(what) + ": invalid chunk size", ctx.pc);
        }
        if (value > (static_cast<std::uint64_t>(body_limit) -
                      static_cast<std::uint64_t>(digit)) /
                         16ULL) {
            throw vm_error(std::string(what) + ": chunk is too large", ctx.pc);
        }
        value = value * 16 + static_cast<std::uint64_t>(digit);
        if (value > body_limit) {
            throw vm_error(std::string(what) + ": chunk is too large", ctx.pc);
        }
    }
    return static_cast<int>(value);
}

std::size_t line_end(const std::string& raw, std::size_t from,
                     std::size_t& skip) {
    const std::size_t crlf = raw.find("\r\n", from);
    if (crlf != std::string::npos) {
        skip = 2;
        return crlf;
    }
    const std::size_t lf = raw.find('\n', from);
    if (lf != std::string::npos) {
        skip = 1;
        return lf;
    }
    return std::string::npos;
}

std::string decode_chunked(native_context& ctx, int fd, std::string& raw,
                           std::size_t at, const char* what) {
    std::string out;
    std::size_t pos = at;
    while (true) {
        std::size_t skip = 0;
        std::size_t end = line_end(raw, pos, skip);
        while (end == std::string::npos) {
            if (!recv_more(ctx, fd, raw, what)) {
                throw vm_error(std::string(what) + ": truncated chunked body",
                               ctx.pc);
            }
            end = line_end(raw, pos, skip);
        }
        const int size = parse_hex_size(ctx, raw.substr(pos, end - pos), what);
        pos = end + skip;
        if (size == 0) {
            // trailers end at an empty line; ignore their contents
            while (true) {
                end = line_end(raw, pos, skip);
                while (end == std::string::npos) {
                    if (!recv_more(ctx, fd, raw, what)) {
                        return out;
                    }
                    end = line_end(raw, pos, skip);
                }
                const std::string line = raw.substr(pos, end - pos);
                pos = end + skip;
                if (line.empty()) {
                    return out;
                }
            }
        }

        const std::size_t need =
            pos + static_cast<std::size_t>(size) + 2;
        while (raw.size() < need) {
            if (!recv_more(ctx, fd, raw, what)) {
                throw vm_error(std::string(what) + ": truncated chunked body",
                               ctx.pc);
            }
        }
        out.append(raw, pos, static_cast<std::size_t>(size));
        if (out.size() > body_limit) {
            throw vm_error(std::string(what) + ": body is too large", ctx.pc);
        }
        pos += static_cast<std::size_t>(size);
        if (raw.compare(pos, 2, "\r\n") == 0) {
            pos += 2;
        } else if (raw[pos] == '\n') {
            pos += 1;
        } else {
            throw vm_error(std::string(what) + ": malformed chunk ending",
                           ctx.pc);
        }
    }
}

response perform(native_context& ctx, const std::string& method,
                 const std::string& url,
                 const std::vector<std::pair<std::string, std::string>>& headers,
                 const std::string* body, const char* what) {
    httpx::url_parts parts = parse_url(ctx, url, what);

    std::string request = method + " " + parts.target + " HTTP/1.0\r\n";
    request += "Host: " + parts.authority() + "\r\n";
    request += "User-Agent: virex/0.9\r\n";
    request += "Accept: */*\r\n";
    request += "Connection: close\r\n";
    for (const auto& header : headers) {
        const std::string name = lower(header.first);
        if (name == "host" || name == "connection" ||
            name == "content-length" || name == "transfer-encoding") {
            continue;
        }
        request += header.first + ": " + header.second + "\r\n";
    }
    if (body != nullptr) {
        request += "Content-Length: " + std::to_string(body->size()) + "\r\n";
    }
    request += "\r\n";
    if (body != nullptr) {
        request += *body;
    }

    int fd = net_detail::connect_tcp(ctx, parts.host, parts.port, what);
    net_detail::set_receive_timeout(fd, default_timeout_ms);
    struct closer {
        int fd;
        ~closer() { net_detail::close_fd(fd); }
    } guard{fd};

    send_all(ctx, fd, request, what);

    std::string raw;
    std::size_t skip = 0;
    std::size_t end = std::string::npos;
    while ((end = find_header_end(raw, skip)) == std::string::npos) {
        if (raw.size() > header_limit) {
            throw vm_error(std::string(what) + ": response headers are too large",
                           ctx.pc);
        }
        if (!recv_more(ctx, fd, raw, what)) {
            throw vm_error(std::string(what) +
                               ": connection closed before headers",
                           ctx.pc);
        }
    }

    const std::string block = raw.substr(0, end);
    const std::size_t body_at = end + skip;

    response out;
    bool first = true;
    std::size_t line_at = 0;
    while (line_at <= block.size()) {
        std::size_t line_skip = 0;
        std::size_t stop = line_end(block, line_at, line_skip);
        if (stop == std::string::npos) {
            stop = block.size();
            line_skip = 0;
        }
        std::string line = block.substr(line_at, stop - line_at);
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (first) {
            first = false;
            if (!starts_with_ci(line, "HTTP/")) {
                throw vm_error(std::string(what) + ": bad status line", ctx.pc);
            }
            const std::size_t space = line.find(' ');
            if (space == std::string::npos || space + 4 > line.size()) {
                throw vm_error(std::string(what) + ": bad status line", ctx.pc);
            }
            out.status = 0;
            for (int i = 1; i <= 3; ++i) {
                const char c = line[space + static_cast<std::size_t>(i)];
                if (c < '0' || c > '9') {
                    throw vm_error(std::string(what) + ": bad status line",
                                   ctx.pc);
                }
                out.status = out.status * 10 + (c - '0');
            }
        } else if (!line.empty()) {
            const std::size_t colon = line.find(':');
            if (colon != std::string::npos) {
                out.headers.emplace_back(lower(trim(line.substr(0, colon))),
                                         trim(line.substr(colon + 1)));
            }
        }
        if (line_skip == 0) {
            break;
        }
        line_at = stop + line_skip;
    }

    const bool head = method == "HEAD";
    if (head || out.status == 204 || out.status == 304) {
        out.body.clear();
        return out;
    }

    const std::string encoding = lower(header_value(out, "transfer-encoding"));
    const std::string length_text = trim(header_value(out, "content-length"));
    if (encoding.find("chunked") != std::string::npos) {
        out.body = decode_chunked(ctx, fd, raw, body_at, what);
        return out;
    }
    if (!length_text.empty()) {
        std::size_t length = 0;
        for (char c : length_text) {
            if (c < '0' || c > '9') {
                throw vm_error(std::string(what) + ": bad content length",
                               ctx.pc);
            }
            const std::size_t digit = static_cast<std::size_t>(c - '0');
            if (length > (body_limit - digit) / 10) {
                throw vm_error(std::string(what) + ": body is too large",
                               ctx.pc);
            }
            length = length * 10 + digit;
        }
        while (raw.size() - body_at < length) {
            if (!recv_more(ctx, fd, raw, what)) {
                throw vm_error(std::string(what) + ": truncated body", ctx.pc);
            }
        }
        out.body = raw.substr(body_at, length);
        return out;
    }

    while (recv_more(ctx, fd, raw, what)) {
        if (raw.size() > body_limit + header_limit) {
            throw vm_error(std::string(what) + ": body is too large", ctx.pc);
        }
    }
    out.body = raw.substr(body_at);
    return out;
}

std::vector<std::pair<std::string, std::string>> want_headers(
    native_context& ctx, value v, const char* what) {
    std::vector<std::pair<std::string, std::string>> headers;
    if (v == null_value) {
        return headers;
    }
    object_header* map = ctx.h.object_of(v);
    if (map == nullptr || map->kind != obj_kind::map) {
        throw vm_error(std::string(what) + " expects a header map or null",
                       ctx.pc);
    }
    const std::uint32_t pairs = map->length / 2;
    for (std::uint32_t i = 0; i < pairs; ++i) {
        const std::string name = want_text(ctx, map_data(map)[2 * i], what);
        const std::string value = want_text(ctx, map_data(map)[2 * i + 1], what);
        if (name.empty() || !valid_header_text(name) ||
            !valid_header_text(value)) {
            throw vm_error(std::string(what) + ": invalid header", ctx.pc);
        }
        headers.emplace_back(name, value);
    }
    return headers;
}

value make_response(native_context& ctx, const response& r,
                    const std::string& url) {
    object_header* headers = ctx.h.alloc_map();
    for (const auto& pair : r.headers) {
        ctx.h.map_set(headers, make_text(ctx, pair.first),
                      make_text(ctx, pair.second));
    }

    object_header* result = ctx.h.alloc_map();
    ctx.h.map_set(result, make_text(ctx, "status"), make_int(r.status));
    ctx.h.map_set(result, make_text(ctx, "ok"),
                  make_int(r.status >= 200 && r.status < 300 ? 1 : 0));
    ctx.h.map_set(result, make_text(ctx, "headers"), make_obj(headers));
    ctx.h.map_set(result, make_text(ctx, "body"), make_text(ctx, r.body));
    ctx.h.map_set(result, make_text(ctx, "url"), make_text(ctx, url));
    return make_obj(result);
}

value request(native_context& ctx, const char* what, std::string method,
              std::string url,
              const std::vector<std::pair<std::string, std::string>>& headers,
              const std::string* body) {
    for (char c : method) {
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'))) {
            throw vm_error(std::string(what) + ": invalid method", ctx.pc);
        }
    }
    for (char& c : method) {
        if (c >= 'a' && c <= 'z') {
            c = static_cast<char>(c - 'a' + 'A');
        }
    }

    for (int redirect = 0; redirect <= max_redirects; ++redirect) {
        response r = perform(ctx, method, url, headers, body, what);
        const bool is_redirect =
            r.status == 301 || r.status == 302 || r.status == 303 ||
            r.status == 307 || r.status == 308;
        const std::string location = header_value(r, "location");
        if (!is_redirect || location.empty() || redirect == max_redirects) {
            return make_response(ctx, r, url);
        }
        url = httpx::resolve_location(parse_url(ctx, url, what),
                                          location);
        if (r.status == 303 ||
            ((r.status == 301 || r.status == 302) && method != "GET" &&
             method != "HEAD")) {
            method = "GET";
            body = nullptr;
        }
    }
    throw vm_error(std::string(what) + ": too many redirects", ctx.pc);
}

value n_http_get(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_net) {
        throw vm_error(std::string("http_get") + " is disabled by sandbox policy", ctx.pc, "security");
    }
    std::string url = want_text(ctx, args[0], "http_get");
    return request(ctx, "http_get", "GET", std::move(url), {}, nullptr);
}

value n_http_post(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_net) {
        throw vm_error(std::string("http_post") + " is disabled by sandbox policy", ctx.pc, "security");
    }
    std::string url = want_text(ctx, args[0], "http_post");
    std::string body = want_text(ctx, args[1], "http_post");
    return request(ctx, "http_post", "POST", std::move(url), {}, &body);
}

value n_http_request(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_net) {
        throw vm_error(std::string("http_request") + " is disabled by sandbox policy", ctx.pc, "security");
    }
    std::string method = want_text(ctx, args[0], "http_request");
    std::string url = want_text(ctx, args[1], "http_request");
    std::vector<std::pair<std::string, std::string>> headers =
        want_headers(ctx, args[2], "http_request");
    std::string body;
    const bool has_body = args[3] != null_value;
    if (has_body) {
        body = want_text(ctx, args[3], "http_request");
    }
    return request(ctx, "http_request", std::move(method), std::move(url),
                   headers, has_body ? &body : nullptr);
}

} // namespace

const native_entry http_native_table[] = {
    {"http_get", 1, n_http_get},
    {"http_post", 2, n_http_post},
    {"http_request", 4, n_http_request},
};

const std::size_t http_native_count =
    sizeof(http_native_table) / sizeof(http_native_table[0]);

} // namespace virex
