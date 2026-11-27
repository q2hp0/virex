#pragma once

#include <cstdint>
#include <string>
#include <system_error>
#include <vector>

namespace virex {
namespace fsx {

struct file_info {
    std::uint64_t size = 0;
    std::uint32_t mode = 0;
    std::uint64_t inode = 0;
    std::int64_t mtime = 0;
    std::int64_t atime = 0;
    std::int64_t ctime = 0;
    std::uint32_t uid = 0;
    std::uint32_t gid = 0;
    bool is_file = false;
    bool is_dir = false;
    bool is_link = false;
};

bool stat_path(const std::string& path, bool follow, file_info& out,
               std::error_code& ec);
std::vector<std::string> list_dir(const std::string& path,
                                  std::error_code& ec,
                                  std::size_t limit = 65536);
std::vector<std::string> walk_tree(const std::string& path,
                                   std::error_code& ec,
                                   std::size_t limit = 65536);
bool make_dirs(const std::string& path, std::error_code& ec);
bool remove_tree(const std::string& path, std::error_code& ec);
bool remove_one(const std::string& path, std::error_code& ec);
bool copy_tree(const std::string& from, const std::string& to,
               std::error_code& ec);
bool copy_file(const std::string& from, const std::string& to,
               std::error_code& ec);

} // namespace fsx
} // namespace virex
