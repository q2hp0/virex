#pragma once

#include <cstddef>
#include <string>

namespace virex {
namespace compressx {

// decompression expands without a separate size field, so a small hostile
// stream could ask for an unbounded result. the cap matches the largest file
// the fs helpers read.
constexpr std::size_t max_output = 256 * 1024 * 1024;

// raw deflate streams, zlib streams with an adler32 trailer, and gzip members
// with a crc32 trailer. levels run from 0 (stored blocks) to 9 (longest match
// search); the deflate writer uses fixed huffman codes with lz77 matches.
bool deflate(const std::string& input, int level, std::string& out,
             std::string& error);
bool inflate(const std::string& input, std::string& out, std::string& error);
bool zlib_compress(const std::string& input, int level, std::string& out,
                   std::string& error);
bool zlib_decompress(const std::string& input, std::string& out,
                     std::string& error);
bool gzip_compress(const std::string& input, int level, std::string& out,
                   std::string& error);
bool gzip_decompress(const std::string& input, std::string& out,
                     std::string& error);

} // namespace compressx
} // namespace virex
