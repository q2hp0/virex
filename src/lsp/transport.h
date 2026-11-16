#pragma once

#include <cstddef>
#include <iosfwd>
#include <string>

namespace virex {
namespace lsp {

// one frame is a header block and a body. a frame larger than this is a client
// bug or an attack, and either way the server should not allocate for it.
constexpr std::size_t max_frame_bytes = 16 * 1024 * 1024;

// reads exactly one content-length framed message. returns false on a clean
// end of stream or on a malformed frame, and only sets error for the latter.
bool read_frame(std::istream& in, std::string& body, std::string& error);

// writes one framed message and flushes it. false means the peer is gone.
bool write_frame(std::ostream& out, const std::string& body);

} // namespace lsp
} // namespace virex
