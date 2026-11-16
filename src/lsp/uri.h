#pragma once

#include <string>

namespace virex {
namespace lsp {

// file uris are the only scheme the server treats as source. other schemes are
// accepted by clients for settings and notebooks, but there is nothing to
// compile from them.
bool is_file_uri(const std::string& uri);

// converts file:///a/b to /a/b and decodes percent escapes. an empty result
// means the uri is not a usable local file uri.
std::string uri_to_path(const std::string& uri);

// converts an absolute path to a file uri. characters outside the unreserved
// set are percent encoded, so spaces and non-ascii paths stay valid.
std::string path_to_uri(const std::string& path);

} // namespace lsp
} // namespace virex
