#include "stdlib/native/fs/fs_io.h"

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace virex {
namespace fsx {

namespace {

std::error_code errno_code() {
    return std::error_code(errno, std::generic_category());
}

std::string temp_root(bool allow_env) {
    if (allow_env) {
        const char* tmp = std::getenv("TMPDIR");
        if (tmp != nullptr && tmp[0] != '\0') {
            return std::string(tmp);
        }
    }
    return "/tmp";
}

bool join_path(std::string& out, const std::string& dir,
               const char* name) {
    if (dir.empty()) {
        return false;
    }
    out = dir;
    if (out.back() != '/') {
        out.push_back('/');
    }
    out += name;
    return true;
}

} // namespace

bool read_file(const std::string& path, std::string& out, std::size_t limit,
               std::error_code& ec) {
    // O_NONBLOCK prevents an indefinite block when opening a FIFO; regular
    // files are unaffected and we verify the type before reading any data.
    const int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NONBLOCK);
    if (fd < 0) {
        ec = errno_code();
        return false;
    }
    struct stat st;
    if (::fstat(fd, &st) != 0) {
        ec = errno_code();
        ::close(fd);
        return false;
    }
    if (!S_ISREG(st.st_mode)) {
        ::close(fd);
        ec = std::make_error_code(std::errc::invalid_argument);
        return false;
    }
    if (st.st_size >= 0 &&
        static_cast<unsigned long long>(st.st_size) > limit) {
        ::close(fd);
        ec = std::make_error_code(std::errc::file_too_large);
        return false;
    }
    // Regular-file reads do not benefit from non-blocking mode; clear it so a
    // short read behaves predictably on filesystems that report readiness oddly.
    const int flags = ::fcntl(fd, F_GETFL);
    if (flags != -1 && (flags & O_NONBLOCK) != 0) {
        ::fcntl(fd, F_SETFL, flags & ~O_NONBLOCK);
    }

    out.clear();
    if (st.st_size > 0) {
        const std::size_t reserve = static_cast<std::size_t>(st.st_size);
        if (reserve <= limit) {
            out.reserve(reserve);
        }
    }
    char buffer[8192];
    while (true) {
        const ssize_t got = ::read(fd, buffer, sizeof(buffer));
        if (got > 0) {
            if (out.size() + static_cast<std::size_t>(got) > limit) {
                ::close(fd);
                out.clear();
                ec = std::make_error_code(std::errc::file_too_large);
                return false;
            }
            out.append(buffer, static_cast<std::size_t>(got));
            continue;
        }
        if (got == 0) {
            break;
        }
        if (errno == EINTR) {
            continue;
        }
        ec = errno_code();
        ::close(fd);
        out.clear();
        return false;
    }
    ::close(fd);
    ec.clear();
    return true;
}

bool write_file(const std::string& path, const std::string& data, bool append,
                std::error_code& ec) {
    const int flags = O_WRONLY | O_CREAT | O_CLOEXEC |
                      (append ? O_APPEND : O_TRUNC);
    const int fd = ::open(path.c_str(), flags, 0644);
    if (fd < 0) {
        ec = errno_code();
        return false;
    }
    std::size_t done = 0;
    while (done < data.size()) {
        const ssize_t wrote =
            ::write(fd, data.data() + done, data.size() - done);
        if (wrote > 0) {
            done += static_cast<std::size_t>(wrote);
            continue;
        }
        if (wrote < 0 && errno == EINTR) {
            continue;
        }
        ec = wrote < 0 ? errno_code()
                       : std::make_error_code(std::errc::io_error);
        ::close(fd);
        return false;
    }
    if (::close(fd) != 0) {
        ec = errno_code();
        return false;
    }
    ec.clear();
    return true;
}

bool touch(const std::string& path, std::error_code& ec) {
    const int fd = ::open(path.c_str(), O_WRONLY | O_CREAT | O_CLOEXEC, 0644);
    if (fd < 0) {
        ec = errno_code();
        return false;
    }
    if (::futimens(fd, nullptr) != 0) {
        ec = errno_code();
        ::close(fd);
        return false;
    }
    ::close(fd);
    ec.clear();
    return true;
}

std::string temp_dir(std::error_code& ec, bool allow_env) {
    std::string pattern;
    if (!join_path(pattern, temp_root(allow_env), "virex-XXXXXX")) {
        ec = std::make_error_code(std::errc::invalid_argument);
        return std::string();
    }
    std::vector<char> buffer(pattern.begin(), pattern.end());
    buffer.push_back('\0');
    if (::mkdtemp(buffer.data()) == nullptr) {
        ec = errno_code();
        return std::string();
    }
    ec.clear();
    return std::string(buffer.data());
}

std::string temp_file(std::error_code& ec, bool allow_env) {
    std::string pattern;
    if (!join_path(pattern, temp_root(allow_env), "virex-XXXXXX")) {
        ec = std::make_error_code(std::errc::invalid_argument);
        return std::string();
    }
    std::vector<char> buffer(pattern.begin(), pattern.end());
    buffer.push_back('\0');
    const int fd = ::mkstemp(buffer.data());
    if (fd < 0) {
        ec = errno_code();
        return std::string();
    }
    ::close(fd);
    ec.clear();
    return std::string(buffer.data());
}

} // namespace fsx
} // namespace virex
