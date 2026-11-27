#include "stdlib/native/fs/fs_ops.h"

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <filesystem>

namespace virex {
namespace fsx {

namespace stdfs = std::filesystem;

std::error_code errno_code() {
    return std::error_code(errno, std::generic_category());
}

bool stat_path(const std::string& path, bool follow, file_info& out,
               std::error_code& ec) {
    struct stat st {};
    const int rc = follow ? ::stat(path.c_str(), &st) : ::lstat(path.c_str(), &st);
    if (rc != 0) {
        ec = errno_code();
        return false;
    }
    out.size = static_cast<std::uint64_t>(st.st_size);
    out.mode = static_cast<std::uint32_t>(st.st_mode);
    out.inode = static_cast<std::uint64_t>(st.st_ino);
    out.mtime = static_cast<std::int64_t>(st.st_mtime);
    out.atime = static_cast<std::int64_t>(st.st_atime);
    out.ctime = static_cast<std::int64_t>(st.st_ctime);
    out.uid = static_cast<std::uint32_t>(st.st_uid);
    out.gid = static_cast<std::uint32_t>(st.st_gid);
    out.is_link = S_ISLNK(st.st_mode);
    out.is_file = S_ISREG(st.st_mode);
    out.is_dir = S_ISDIR(st.st_mode);
    ec.clear();
    return true;
}

std::vector<std::string> list_dir(const std::string& path,
                                  std::error_code& ec,
                                  std::size_t limit) {
    std::vector<std::string> names;
    std::error_code walk_ec;
    stdfs::directory_iterator it(path, walk_ec);
    if (walk_ec) {
        ec = walk_ec;
        return names;
    }
    for (const stdfs::directory_iterator end; it != end;
         it.increment(walk_ec)) {
        if (walk_ec) {
            ec = walk_ec;
            return names;
        }
        if (names.size() >= limit) {
            ec = std::make_error_code(std::errc::result_out_of_range);
            names.clear();
            return names;
        }
        names.push_back(it->path().filename().string());
    }
    std::sort(names.begin(), names.end());
    ec.clear();
    return names;
}

std::vector<std::string> walk_tree(const std::string& path,
                                   std::error_code& ec,
                                   std::size_t limit) {
    std::vector<std::string> out;
    std::error_code walk_ec;
    stdfs::recursive_directory_iterator it(path, walk_ec);
    if (walk_ec) {
        ec = walk_ec;
        return out;
    }
    for (const stdfs::recursive_directory_iterator end; it != end;
         it.increment(walk_ec)) {
        if (walk_ec) {
            ec = walk_ec;
            return out;
        }
        if (out.size() >= limit) {
            ec = std::make_error_code(std::errc::result_out_of_range);
            out.clear();
            return out;
        }
        out.push_back(it->path().lexically_relative(path).string());
    }
    std::sort(out.begin(), out.end());
    ec.clear();
    return out;
}

bool make_dirs(const std::string& path, std::error_code& ec) {
    if (path.empty()) {
        ec = std::make_error_code(std::errc::invalid_argument);
        return false;
    }
    ec.clear();
    stdfs::create_directories(path, ec);
    if (ec) {
        return false;
    }
    return true;
}

bool remove_tree(const std::string& path, std::error_code& ec) {
    // remove_all does not descend through a directory symlink, which is the
    // only safe way to interpret "remove this tree".
    ec.clear();
    stdfs::remove_all(path, ec);
    return !ec;
}

bool remove_one(const std::string& path, std::error_code& ec) {
    ec.clear();
    if (!stdfs::remove(path, ec)) {
        if (!ec) {
            ec = std::make_error_code(std::errc::no_such_file_or_directory);
        }
        return false;
    }
    return true;
}

bool copy_tree(const std::string& from, const std::string& to,
               std::error_code& ec) {
    ec.clear();
    stdfs::copy(from, to,
                stdfs::copy_options::recursive |
                    stdfs::copy_options::copy_symlinks,
                ec);
    return !ec;
}

bool copy_file(const std::string& from, const std::string& to,
               std::error_code& ec) {
    ec.clear();
    stdfs::copy_file(from, to, stdfs::copy_options::overwrite_existing, ec);
    return !ec;
}

} // namespace fsx
} // namespace virex
