#include "stdlib/native/http/message.h"

#include <cstdint>

namespace virex {
namespace httpx {

namespace {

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

bool split_head(const std::string& raw, std::string& head, std::string& body) {
    const std::size_t crlf = raw.find("\r\n\r\n");
    if (crlf != std::string::npos) {
        head = raw.substr(0, crlf);
        body = raw.substr(crlf + 4);
        return true;
    }
    const std::size_t lf = raw.find("\n\n");
    if (lf != std::string::npos) {
        head = raw.substr(0, lf);
        body = raw.substr(lf + 2);
        return true;
    }
    return false;
}

bool read_start_line(const std::string& line, http_message& out) {
    const std::size_t space = line.find(' ');
    if (space == std::string::npos) {
        return false;
    }
    const std::string start = line.substr(0, space);
    const std::string rest = trim(line.substr(space + 1));
    const std::size_t next = rest.find(' ');

    if (start.compare(0, 5, "HTTP/") == 0) {
        const std::string code = next == std::string::npos
                                     ? rest
                                     : rest.substr(0, next);
        if (code.size() != 3) {
            return false;
        }
        int status = 0;
        for (char c : code) {
            if (c < '0' || c > '9') {
                return false;
            }
            status = status * 10 + (c - '0');
        }
        out.version = start;
        out.status = status;
        out.reason = next == std::string::npos ? std::string()
                                              : trim(rest.substr(next + 1));
        out.method.clear();
        out.target.clear();
        return status != 0;
    }

    out.method = start;
    out.target = next == std::string::npos ? rest : rest.substr(0, next);
    out.version = next == std::string::npos ? std::string()
                                            : trim(rest.substr(next + 1));
    out.status = 0;
    out.reason.clear();
    return !out.method.empty() && !out.target.empty();
}

bool read_head(const std::string& head, http_message& out) {
    std::size_t at = 0;
    bool first = true;
    while (at <= head.size()) {
        const std::size_t newline = head.find('\n', at);
        const std::size_t stop =
            newline == std::string::npos ? head.size() : newline;
        std::string line = head.substr(at, stop - at);
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        at = newline == std::string::npos ? head.size() + 1 : newline + 1;

        if (first) {
            first = false;
            if (!read_start_line(line, out)) {
                return false;
            }
            continue;
        }
        if (line.empty()) {
            continue;
        }
        const std::size_t colon = line.find(':');
        if (colon == std::string::npos) {
            continue;
        }
        out.headers.emplace_back(lower(trim(line.substr(0, colon))),
                                 trim(line.substr(colon + 1)));
    }
    return true;
}

} // namespace

bool parse_request(const std::string& raw, http_message& out,
                   std::string& error) {
    out = http_message{};
    std::string head;
    std::string body;
    if (!split_head(raw, head, body)) {
        error = "missing blank line after headers";
        return false;
    }
    if (!read_head(head, out) || out.method.empty()) {
        error = "bad request line";
        return false;
    }
    out.body = body;
    return true;
}

bool parse_response(const std::string& raw, http_message& out,
                    std::string& error) {
    out = http_message{};
    std::string head;
    std::string body;
    if (!split_head(raw, head, body)) {
        error = "missing blank line after headers";
        return false;
    }
    if (!read_head(head, out) || out.status == 0) {
        error = "bad status line";
        return false;
    }
    out.body = body;
    return true;
}

std::string build_request(const std::string& method, const std::string& target,
                          const header_list& headers, const std::string* body) {
    std::string out = method + " " + target + " HTTP/1.0\r\n";
    for (const auto& header : headers) {
        out += header.first + ": " + header.second + "\r\n";
    }
    if (body != nullptr) {
        out += "Content-Length: " + std::to_string(body->size()) + "\r\n";
    }
    out += "\r\n";
    if (body != nullptr) {
        out += *body;
    }
    return out;
}

std::string build_response(int status, const header_list& headers,
                           const std::string& body) {
    std::string out = "HTTP/1.0 " + std::to_string(status) + " " +
                      status_text(status) + "\r\n";
    for (const auto& header : headers) {
        out += header.first + ": " + header.second + "\r\n";
    }
    out += "Content-Length: " + std::to_string(body.size()) + "\r\n";
    out += "Connection: close\r\n\r\n";
    out += body;
    return out;
}

std::string status_text(int status) {
    switch (status) {
    case 100: return "Continue";
    case 101: return "Switching Protocols";
    case 200: return "OK";
    case 201: return "Created";
    case 202: return "Accepted";
    case 204: return "No Content";
    case 206: return "Partial Content";
    case 301: return "Moved Permanently";
    case 302: return "Found";
    case 303: return "See Other";
    case 304: return "Not Modified";
    case 307: return "Temporary Redirect";
    case 308: return "Permanent Redirect";
    case 400: return "Bad Request";
    case 401: return "Unauthorized";
    case 403: return "Forbidden";
    case 404: return "Not Found";
    case 405: return "Method Not Allowed";
    case 408: return "Request Timeout";
    case 409: return "Conflict";
    case 410: return "Gone";
    case 411: return "Length Required";
    case 413: return "Payload Too Large";
    case 415: return "Unsupported Media Type";
    case 418: return "I'm a Teapot";
    case 422: return "Unprocessable Entity";
    case 429: return "Too Many Requests";
    case 500: return "Internal Server Error";
    case 501: return "Not Implemented";
    case 502: return "Bad Gateway";
    case 503: return "Service Unavailable";
    case 504: return "Gateway Timeout";
    default: return "Unknown";
    }
}

} // namespace httpx
} // namespace virex
