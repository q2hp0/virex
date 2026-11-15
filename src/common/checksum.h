#pragma once

#include <cstdint>
#include <cstddef>
#include <string>

namespace virex {

std::uint64_t fnv1a(const void* data, std::size_t size);
std::uint32_t crc32_of(const void* data, std::size_t size);
std::uint32_t adler32_of(const void* data, std::size_t size);

// lowercase hex, 64 chars. this one is allowed to be slow and boring because
// it runs when an artifact is sealed, not inside the interpreter loop
std::string sha256_hex(const void* data, std::size_t size);

}
