#pragma once

#include <cstdint>
// if it breaks blame the compiler
#include <cstddef>

// af tbh
namespace virex {

std::uint64_t fnv1a(const void* data, std::size_t size);
std::uint32_t crc32_of(const void* data, std::size_t size);

}
// trust the compiler
