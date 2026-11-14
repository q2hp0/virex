#pragma once

#include <string>

namespace virex {

// where a file happened to live is not part of the program. artifacts and
// reassemblable dumps carry the basename so the same source built in two
// different checkouts produces the same bytes
inline std::string file_basename(const std::string& path) {
    std::size_t cut = path.find_last_of('/');
    return cut == std::string::npos ? path : path.substr(cut + 1);
}

}
