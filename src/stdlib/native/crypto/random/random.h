#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace virex {
namespace crypto {

// returns false only when the operating system refuses to hand out entropy.
bool random_bytes(std::string& out, std::size_t count);
bool random_below(std::uint64_t bound, std::uint64_t& out);
std::string uuid4();

} // namespace crypto
} // namespace virex
