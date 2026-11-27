#pragma once

#include <string>

namespace gocpp {

inline bool fs_valid_path(const std::string& name) {
    if (name.empty()) return false;
    if (name == ".") return true;
    // must use only forward slashes, no leading slash, no . or .. elements,
    // and no empty elements.
    if (name[0] == '/') return false;
    std::size_t i = 0;
    while (i <= name.size()) {
        std::size_t j = name.find('/', i);
        if (j == std::string::npos) j = name.size();
        std::string elem = name.substr(i, j - i);
        if (elem.empty() || elem == "." || elem == "..") {
            return false;
        }
        if (j == name.size()) break;
        i = j + 1;
    }
    return true;
}

inline Error fs_err_invalid() { return new_error("invalid argument"); }
inline Error fs_err_permission() { return new_error("permission denied"); }
inline Error fs_err_exist() { return new_error("file already exists"); }
inline Error fs_err_not_exist() { return new_error("file does not exist"); }
inline Error fs_err_closed() { return new_error("file already closed"); }

} // namespace gocpp
