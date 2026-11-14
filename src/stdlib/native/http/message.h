#pragma once

#include <string>
#include <utility>
#include <vector>

namespace virex {
namespace httpx {

using header_list = std::vector<std::pair<std::string, std::string>>;

struct http_message {
    std::string version;
    // request fields
    std::string method;
    std::string target;
    // response fields
    int status = 0;
    std::string reason;
    // header names are lowercased so lookups do not care about the wire case
    header_list headers;
    std::string body;
};

// parsing stops at the blank line and keeps the rest as the body. a request
// body may still be waiting on the socket, so callers that need it read by
// content length themselves.
bool parse_request(const std::string& raw, http_message& out, std::string& error);
bool parse_response(const std::string& raw, http_message& out,
                    std::string& error);

std::string build_request(const std::string& method, const std::string& target,
                          const header_list& headers, const std::string* body);
std::string build_response(int status, const header_list& headers,
                           const std::string& body);

std::string status_text(int status);

} // namespace httpx
} // namespace virex
