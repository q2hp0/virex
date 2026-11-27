#include "stdlib/native/http/http_extra_native.h"

#include "stdlib/native/http/message.h"
#include "stdlib/native/http/url.h"
#include "stdlib/native/net/net_native.h"
#include "stdlib/native/native_util.h"

#include <fcntl.h>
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

using native::text;
using native::want_int;
using native::want_map;
using native::want_text;

constexpr std::size_t header_limit = 256 * 1024;
constexpr std::size_t body_limit = 64 * 1024 * 1024;
constexpr int accept_timeout_ms = 15000;

bool valid_header_text(const std::string& value) {
    return value.find('\r') == std::string::npos &&
           value.find('\n') == std::string::npos;
}

httpx::header_list want_headers(native_context& ctx, value v, const char* what) {
    httpx::header_list headers;
    if (v == null_value) {
        return headers;
    }
    object_header* map = want_map(ctx, v, what);
    const std::uint32_t pairs = map->length / 2;
    for (std::uint32_t i = 0; i < pairs; ++i) {
        const std::string name = want_text(ctx, map->items[2 * i], what);
        const std::string value_text =
            want_text(ctx, map->items[2 * i + 1], what);
        if (name.empty() || !valid_header_text(name) ||
            !valid_header_text(value_text)) {
            throw vm_error(std::string(what) + ": invalid header", ctx.pc);
        }
        headers.emplace_back(name, value_text);
    }
    return headers;
}

value headers_map(native_context& ctx, const httpx::header_list& headers) {
    object_header* out = ctx.h.alloc_map();
    for (const auto& header : headers) {
        value existing = null_value;
        if (ctx.h.map_get(out, text(ctx, header.first), existing)) {
            const std::string joined =
                want_text(ctx, existing, "http_headers") + ", " + header.second;
            ctx.h.map_set(out, text(ctx, header.first), text(ctx, joined));
            continue;
        }
        ctx.h.map_set(out, text(ctx, header.first), text(ctx, header.second));
    }
    return make_obj(out);
}

std::string header_value(const httpx::header_list& headers,
                         const char* name) {
    std::string out;
    for (const auto& header : headers) {
        if (header.first != name) {
            continue;
        }
        if (!out.empty()) {
            out += ", ";
        }
        out += header.second;
    }
    return out;
}

value n_parse_url(native_context& ctx, const value* args, std::size_t) {
    httpx::url_parts parts;
    std::string error;
    if (!httpx::parse_url(want_text(ctx, args[0], "http_parse_url"), parts,
                          error)) {
        throw vm_error("http_parse_url: " + error, ctx.pc);
    }
    object_header* out = ctx.h.alloc_map();
    native::set_text(ctx, out, "scheme", text(ctx, parts.scheme));
    native::set_text(ctx, out, "host", text(ctx, parts.host));
    native::set_text(ctx, out, "port", make_int(parts.port));
    native::set_text(ctx, out, "path", text(ctx, parts.path));
    native::set_text(ctx, out, "query", text(ctx, parts.query));
    native::set_text(ctx, out, "fragment", text(ctx, parts.fragment));
    native::set_text(ctx, out, "target", text(ctx, parts.target));
    native::set_text(ctx, out, "url", text(ctx, parts.canonical));
    return make_obj(out);
}

value n_build_url(native_context& ctx, const value* args, std::size_t) {
    object_header* parts = want_map(ctx, args[0], "http_build_url");
    httpx::url_parts out;

    value host = null_value;
    if (!ctx.h.map_get(parts, text(ctx, "host"), host)) {
        throw vm_error("http_build_url: host is required", ctx.pc);
    }
    out.host = want_text(ctx, host, "http_build_url");
    if (out.host.empty()) {
        throw vm_error("http_build_url: host is empty", ctx.pc);
    }

    value port = null_value;
    if (ctx.h.map_get(parts, text(ctx, "port"), port)) {
        const std::int64_t number = want_int(ctx, port, "http_build_url");
        if (number < 1 || number > 65535) {
            throw vm_error("http_build_url: port is out of range", ctx.pc);
        }
        out.port = static_cast<int>(number);
    }

    value field = null_value;
    if (ctx.h.map_get(parts, text(ctx, "path"), field)) {
        out.path = want_text(ctx, field, "http_build_url");
        if (out.path.empty()) {
            out.path = "/";
        }
    }
    if (ctx.h.map_get(parts, text(ctx, "query"), field)) {
        out.has_query = true;
        out.query = want_text(ctx, field, "http_build_url");
    }
    if (ctx.h.map_get(parts, text(ctx, "fragment"), field)) {
        out.fragment = want_text(ctx, field, "http_build_url");
    }
    return text(ctx, httpx::build_url(out));
}

value n_parse_query(native_context& ctx, const value* args, std::size_t) {
    std::string source = want_text(ctx, args[0], "http_parse_query");
    if (!source.empty() && source.front() == '?') {
        source.erase(0, 1);
    }
    object_header* out = ctx.h.alloc_map();
    std::size_t at = 0;
    while (at <= source.size()) {
        const std::size_t amp = source.find('&', at);
        const std::size_t stop =
            amp == std::string::npos ? source.size() : amp;
        const std::string pair = source.substr(at, stop - at);
        if (!pair.empty()) {
            const std::size_t equals = pair.find('=');
            const std::string name = httpx::percent_decode(
                equals == std::string::npos ? pair : pair.substr(0, equals));
            const std::string value_text =
                equals == std::string::npos
                    ? std::string()
                    : httpx::percent_decode(pair.substr(equals + 1));
            ctx.h.map_set(out, text(ctx, name), text(ctx, value_text));
        }
        if (amp == std::string::npos) {
            break;
        }
        at = amp + 1;
    }
    return make_obj(out);
}

value n_build_query(native_context& ctx, const value* args, std::size_t) {
    object_header* map = want_map(ctx, args[0], "http_build_query");
    std::string out;
    const std::uint32_t pairs = map->length / 2;
    for (std::uint32_t i = 0; i < pairs; ++i) {
        if (!out.empty()) {
            out.push_back('&');
        }
        out += httpx::percent_encode(
            want_text(ctx, map->items[2 * i], "http_build_query"));
        out.push_back('=');
        out += httpx::percent_encode(
            want_text(ctx, map->items[2 * i + 1], "http_build_query"));
    }
    return text(ctx, out);
}

value n_status_text(native_context& ctx, const value* args, std::size_t) {
    return text(ctx, httpx::status_text(
                         static_cast<int>(want_int(ctx, args[0],
                                                   "http_status_text"))));
}

value n_parse_request(native_context& ctx, const value* args, std::size_t) {
    httpx::http_message message;
    std::string error;
    if (!httpx::parse_request(want_text(ctx, args[0], "http_parse_request"),
                              message, error)) {
        throw vm_error("http_parse_request: " + error, ctx.pc);
    }
    object_header* out = ctx.h.alloc_map();
    native::set_text(ctx, out, "method", text(ctx, message.method));
    native::set_text(ctx, out, "target", text(ctx, message.target));
    native::set_text(ctx, out, "version", text(ctx, message.version));
    native::set_text(ctx, out, "headers", headers_map(ctx, message.headers));
    native::set_text(ctx, out, "body", text(ctx, message.body));
    return make_obj(out);
}

value n_parse_response(native_context& ctx, const value* args, std::size_t) {
    httpx::http_message message;
    std::string error;
    if (!httpx::parse_response(want_text(ctx, args[0], "http_parse_response"),
                               message, error)) {
        throw vm_error("http_parse_response: " + error, ctx.pc);
    }
    object_header* out = ctx.h.alloc_map();
    native::set_text(ctx, out, "version", text(ctx, message.version));
    native::set_text(ctx, out, "status", make_int(message.status));
    native::set_text(ctx, out, "reason", text(ctx, message.reason));
    native::set_text(ctx, out, "headers", headers_map(ctx, message.headers));
    native::set_text(ctx, out, "body", text(ctx, message.body));
    return make_obj(out);
}

value n_build_request(native_context& ctx, const value* args, std::size_t argc) {
    const std::string method = want_text(ctx, args[0], "http_build_request");
    const std::string target = want_text(ctx, args[1], "http_build_request");
    if (method.empty() ||
        method.find_first_of(" \t\r\n") != std::string::npos) {
        throw vm_error("http_build_request: invalid method", ctx.pc);
    }
    if (target.empty() || !valid_header_text(target) ||
        target.find(' ') != std::string::npos) {
        throw vm_error("http_build_request: invalid target", ctx.pc);
    }
    const httpx::header_list headers =
        want_headers(ctx, args[2], "http_build_request");
    std::string body;
    const bool has_body = argc > 3 && args[3] != null_value;
    if (has_body) {
        body = want_text(ctx, args[3], "http_build_request");
    }
    return text(ctx, httpx::build_request(method, target, headers,
                                          has_body ? &body : nullptr));
}

value n_build_response(native_context& ctx, const value* args,
                       std::size_t argc) {
    const std::int64_t status = want_int(ctx, args[0], "http_build_response");
    if (status < 100 || status > 599) {
        throw vm_error("http_build_response expects a status from 100 to 599",
                       ctx.pc);
    }
    const httpx::header_list headers =
        want_headers(ctx, args[1], "http_build_response");
    std::string body;
    if (argc > 2 && args[2] != null_value) {
        body = want_text(ctx, args[2], "http_build_response");
    }
    return text(ctx,
                httpx::build_response(static_cast<int>(status), headers, body));
}

int want_fd(native_context& ctx, value v, const char* what) {
    int fd = -1;
    if (!net_detail::fd_of(static_cast<int>(want_int(ctx, v, what)), fd)) {
        throw vm_error(std::string(what) + ": unknown socket handle", ctx.pc);
    }
    return fd;
}

value n_accept(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_net) {
        throw vm_error("http_accept is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    const int listener = want_fd(ctx, args[0], "http_accept");
    int fd = -1;
    do {
        fd = ::accept(listener, nullptr, nullptr);
    } while (fd < 0 && errno == EINTR);
    if (fd < 0) {
        throw vm_error("http_accept: " + std::string(std::strerror(errno)),
                       ctx.pc);
    }
    int flags = ::fcntl(fd, F_GETFD);
    if (flags >= 0) {
        ::fcntl(fd, F_SETFD, flags | FD_CLOEXEC);
    }
    net_detail::set_receive_timeout(fd, accept_timeout_ms);
    const int handle = net_detail::register_fd(fd, 1);

    std::string raw;
    char buffer[8192];
    std::size_t header_at = std::string::npos;
    while (header_at == std::string::npos) {
        const std::size_t crlf = raw.find("\r\n\r\n");
        const std::size_t lf = raw.find("\n\n");
        header_at = crlf != std::string::npos
                        ? crlf + 4
                        : (lf != std::string::npos ? lf + 2
                                                   : std::string::npos);
        if (header_at != std::string::npos) {
            break;
        }
        if (raw.size() > header_limit) {
            net_detail::close_handle(handle);
            throw vm_error("http_accept: request headers are too large",
                           ctx.pc);
        }
        ssize_t got = -1;
        do {
            got = ::recv(fd, buffer, sizeof(buffer), 0);
        } while (got < 0 && errno == EINTR);
        if (got < 0) {
            const int error = errno;
            net_detail::close_handle(handle);
            if (error == EAGAIN || error == EWOULDBLOCK) {
                throw vm_error("http_accept: timed out", ctx.pc);
            }
            throw vm_error("http_accept: " + std::string(std::strerror(error)),
                           ctx.pc);
        }
        if (got == 0) {
            net_detail::close_handle(handle);
            throw vm_error("http_accept: connection closed before headers",
                           ctx.pc);
        }
        raw.append(buffer, static_cast<std::size_t>(got));
    }

    httpx::http_message message;
    std::string error;
    if (!httpx::parse_request(raw, message, error)) {
        net_detail::close_handle(handle);
        throw vm_error("http_accept: " + error, ctx.pc);
    }

    const std::string encoding = header_value(message.headers,
                                              "transfer-encoding");
    if (encoding.find("chunked") != std::string::npos) {
        net_detail::close_handle(handle);
        throw vm_error("http_accept: chunked request bodies are not supported",
                       ctx.pc);
    }

    const std::string length_text = header_value(message.headers,
                                                 "content-length");
    std::size_t length = 0;
    if (!length_text.empty()) {
        for (char c : length_text) {
            if (c < '0' || c > '9') {
                net_detail::close_handle(handle);
                throw vm_error("http_accept: bad content length", ctx.pc);
            }
            const std::size_t digit = static_cast<std::size_t>(c - '0');
            if (length > (body_limit - digit) / 10) {
                net_detail::close_handle(handle);
                throw vm_error("http_accept: body is too large", ctx.pc);
            }
            length = length * 10 + digit;
        }
    }
    while (raw.size() - header_at < length) {
        ssize_t got = -1;
        do {
            got = ::recv(fd, buffer, sizeof(buffer), 0);
        } while (got < 0 && errno == EINTR);
        if (got <= 0) {
            const int error = errno;
            net_detail::close_handle(handle);
            if (got < 0 && (error == EAGAIN || error == EWOULDBLOCK)) {
                throw vm_error("http_accept: timed out", ctx.pc);
            }
            throw vm_error("http_accept: truncated body", ctx.pc);
        }
        raw.append(buffer, static_cast<std::size_t>(got));
    }

    const std::string target = message.target;
    const std::size_t question = target.find('?');
    const std::string path =
        question == std::string::npos ? target : target.substr(0, question);
    const std::string query =
        question == std::string::npos ? std::string()
                                      : target.substr(question + 1);

    object_header* out = ctx.h.alloc_map();
    native::set_text(ctx, out, "handle", make_int(handle));
    native::set_text(ctx, out, "method", text(ctx, message.method));
    native::set_text(ctx, out, "target", text(ctx, target));
    native::set_text(ctx, out, "path", text(ctx, path.empty() ? "/" : path));
    native::set_text(ctx, out, "query", text(ctx, query));
    native::set_text(ctx, out, "version", text(ctx, message.version));
    native::set_text(ctx, out, "headers", headers_map(ctx, message.headers));
    native::set_text(ctx, out, "body",
                     text(ctx, raw.substr(header_at, length)));
    return make_obj(out);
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
            throw vm_error(std::string(what) + ": " +
                               (n < 0 ? std::strerror(errno)
                                      : "connection closed while sending"),
                           ctx.pc);
        }
        sent += static_cast<std::size_t>(n);
    }
}

value n_respond(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_net) {
        throw vm_error("http_respond is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    const std::int64_t handle = want_int(ctx, args[0], "http_respond");
    const int fd = want_fd(ctx, args[0], "http_respond");
    const std::int64_t status = want_int(ctx, args[1], "http_respond");
    if (status < 100 || status > 599) {
        net_detail::close_handle(static_cast<int>(handle));
        throw vm_error("http_respond expects a status from 100 to 599", ctx.pc);
    }
    const httpx::header_list headers =
        want_headers(ctx, args[2], "http_respond");
    std::string body;
    if (args[3] != null_value) {
        body = want_text(ctx, args[3], "http_respond");
    }
    const std::string raw =
        httpx::build_response(static_cast<int>(status), headers, body);
    try {
        send_all(ctx, fd, raw, "http_respond");
    } catch (...) {
        net_detail::close_handle(static_cast<int>(handle));
        throw;
    }
    net_detail::close_handle(static_cast<int>(handle));
    return null_value;
}

} // namespace

const native_entry http_extra_native_table[] = {
    {"http_parse_url", 1, n_parse_url},
    {"http_build_url", 1, n_build_url},
    {"http_parse_query", 1, n_parse_query},
    {"http_build_query", 1, n_build_query},
    {"http_status_text", 1, n_status_text},
    {"http_parse_request", 1, n_parse_request},
    {"http_parse_response", 1, n_parse_response},
    {"http_build_request", 3, n_build_request, 3, 4},
    {"http_build_response", 2, n_build_response, 2, 3},
    {"http_accept", 1, n_accept},
    {"http_respond", 4, n_respond},
};

const std::size_t http_extra_native_count =
    sizeof(http_extra_native_table) / sizeof(http_extra_native_table[0]);

} // namespace virex
