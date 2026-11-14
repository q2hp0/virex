#pragma once

#include <string>

namespace virex {
namespace encoding {

// ascii85 and z85 both pack four bytes into five printable characters, but
// they use different alphabets and ascii85 allows a short final group.
std::string base85_encode(const std::string& data);
bool base85_decode(const std::string& text, std::string& out);

bool z85_encode(const std::string& data, std::string& out);
bool z85_decode(const std::string& text, std::string& out);

} // namespace encoding
} // namespace virex
