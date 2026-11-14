#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace virex {
namespace unicode {

// byte oriented utf-8. these helpers reject overlong forms and surrogates so a
// string that passes validation can be re-encoded without surprises.
bool valid(const std::string& text);
bool count(const std::string& text, std::size_t& out);
bool decode(const std::string& text, std::vector<std::uint32_t>& out);
bool encode(const std::vector<std::uint32_t>& points, std::string& out);

} // namespace unicode
} // namespace virex
