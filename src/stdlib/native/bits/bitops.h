#pragma once

#include <cstdint>
#include <string>

namespace virex {
namespace bits {

int popcount(std::uint64_t x);
int clz(std::uint64_t x);
int ctz(std::uint64_t x);
std::uint64_t rotl(std::uint64_t x, int amount);
std::uint64_t rotr(std::uint64_t x, int amount);

std::uint64_t bswap16(std::uint64_t x);
std::uint64_t bswap32(std::uint64_t x);
std::uint64_t bswap64(std::uint64_t x);

std::string pack16(std::uint64_t x);
std::string pack32(std::uint64_t x);
std::string pack64(std::uint64_t x);
std::uint64_t unpack(const std::string& bytes, std::size_t offset,
                     std::size_t width);

} // namespace bits
} // namespace virex
