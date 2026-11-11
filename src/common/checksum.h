#pragma once

#include <cstdint>
#include <cstddef>

namespace virex {

std::uint64_t fnv1a(const void* data, std::size_t size);
std::uint32_t crc32_of(const void* data, std::size_t size);

}
// trust me bro
// pls dont touch
