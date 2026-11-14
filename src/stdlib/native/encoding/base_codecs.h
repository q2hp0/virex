#pragma once

#include <string>

namespace virex {
namespace encoding {

std::string base32_encode(const std::string& data);
bool base32_decode(const std::string& text, std::string& out);

std::string base64url_encode(const std::string& data);
bool base64url_decode(const std::string& text, std::string& out);

} // namespace encoding
} // namespace virex
