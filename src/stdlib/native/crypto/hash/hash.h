#pragma once

#include <string>

namespace virex {
namespace crypto {

// the digest functions return raw bytes. callers that want text use the hex
// wrapper in the native layer.
std::string sha256(const std::string& data);
std::string sha1(const std::string& data);
std::string hmac_sha256(const std::string& key, const std::string& data);

std::string to_hex(const std::string& bytes);

} // namespace crypto
} // namespace virex
