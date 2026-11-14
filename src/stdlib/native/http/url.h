#pragma once

#include <string>

namespace virex {
namespace httpx {

// one parsed absolute http url. target is what goes on the request line while
// the other fields keep the pieces addressable by scripts and by the client.
struct url_parts {
    std::string scheme = "http";
    std::string host;
    int port = 80;
    std::string path = "/";
    std::string query;
    bool has_query = false;
    std::string fragment;
    std::string target = "/";
    std::string canonical;

    std::string authority() const;
};

// error receives a short cause when parsing fails, without any "http_" prefix.
bool parse_url(const std::string& url, url_parts& out, std::string& error);

// resolves an absolute, scheme relative, root relative or directory relative
// location against a base url.
std::string resolve_location(const url_parts& base, const std::string& location);

std::string build_url(const url_parts& parts);

std::string percent_decode(const std::string& text);
std::string percent_encode(const std::string& text);

} // namespace httpx
} // namespace virex
