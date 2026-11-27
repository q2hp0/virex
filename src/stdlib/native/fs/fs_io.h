#pragma once

#include <cstddef>
#include <string>
#include <system_error>

namespace virex {
namespace fsx {

bool read_file(const std::string& path, std::string& out, std::size_t limit,
               std::error_code& ec);
bool write_file(const std::string& path, const std::string& data, bool append,
                std::error_code& ec);
bool touch(const std::string& path, std::error_code& ec);
std::string temp_dir(std::error_code& ec, bool allow_env = true);
std::string temp_file(std::error_code& ec, bool allow_env = true);

} // namespace fsx
} // namespace virex
