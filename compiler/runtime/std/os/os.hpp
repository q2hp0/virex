#ifndef GOCPP_STD_OS_OS_HPP
#define GOCPP_STD_OS_OS_HPP

// os package runtime support for c++ emitted by the go to c++ compiler.

#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <string>
#include <sys/stat.h>
#include <tuple>
#include <unistd.h>
#include <utility>
#include <vector>

#include "../io/sentinels.hpp"

namespace gocpp {

// os package. the subset covers the file and directory calls a command line
// program needs, all over posix. errors carry go's "op path: reason" shape.
inline std::string os_reason(int code) {
    // go's syscall error text is lower case ("no such file or directory"),
    // while strerror capitalises the first word on glibc.
    std::string reason = std::strerror(code);
    if (!reason.empty() && reason[0] >= 'A' && reason[0] <= 'Z') {
        reason[0] = static_cast<char>(reason[0] - 'A' + 'a');
    }
    return reason;
}

inline Error os_error(const std::string& op, const std::string& path,
                      int code) {
    return new_sys_error(op + " " + path + ": " + os_reason(code), code);
}

inline std::tuple<Slice<std::uint8_t>, Error> os_read_file(
    const std::string& name) {
    constexpr std::size_t max_read_all = 256u * 1024u * 1024u;
    std::FILE* f = std::fopen(name.c_str(), "rb");
    if (f == nullptr) {
        return std::make_tuple(Slice<std::uint8_t>(),
                               os_error("open", name, errno));
    }
    std::vector<std::uint8_t> data;
    char buf[65536];
    while (true) {
        const std::size_t n = std::fread(buf, 1, sizeof(buf), f);
        if (n > 0) {
            if (data.size() > max_read_all - n) {
                std::fclose(f);
                return std::make_tuple(Slice<std::uint8_t>(),
                                       new_error("read " + name + ": file too large"));
            }
            data.insert(data.end(), buf, buf + n);
        }
        if (n < sizeof(buf)) {
            break;
        }
    }
    const bool bad = std::ferror(f) != 0;
    const int code = errno;
    std::fclose(f);
    if (bad) {
        return std::make_tuple(Slice<std::uint8_t>(),
                               os_error("read", name, code));
    }
    return std::make_tuple(bytes_from_vector(std::move(data)), Error{});
}

inline Error os_write_file(const std::string& name,
                           const Slice<std::uint8_t>& data,
                           std::int64_t perm) {
    const int fd = ::open(name.c_str(),
                          O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC,
                          static_cast<mode_t>(perm));
    if (fd < 0) {
        return os_error("open", name, errno);
    }
    std::FILE* f = ::fdopen(fd, "wb");
    if (f == nullptr) {
        const int code = errno;
        ::close(fd);
        return os_error("open", name, code);
    }
    const std::vector<std::uint8_t> bytes = bytes_data(data);
    const std::size_t wrote = bytes.empty()
        ? 0
        : std::fwrite(bytes.data(), 1, bytes.size(), f);
    const bool short_write = wrote != bytes.size();
    const int code = errno;
    const int closed = std::fclose(f);
    if (short_write) {
        return os_error("write", name, code);
    }
    if (closed != 0) {
        return os_error("close", name, errno);
    }
    return Error{};
}

inline Error os_mkdir(const std::string& path, std::int64_t perm) {
    if (::mkdir(path.c_str(), static_cast<mode_t>(perm)) != 0) {
        return os_error("mkdir", path, errno);
    }
    return Error{};
}

inline Error os_mkdir_all(const std::string& path, std::int64_t perm) {
    if (path.empty()) {
        return os_error("mkdir", path, ENOENT);
    }
    std::string cur;
    std::size_t i = 0;
    if (path[0] == '/') {
        cur = "/";
        i = 1;
    }
    while (i <= path.size()) {
        std::size_t next = path.find('/', i);
        if (next == std::string::npos) {
            next = path.size();
        }
        const std::string part = path.substr(i, next - i);
        if (!part.empty()) {
            if (!cur.empty() && cur.back() != '/') {
                cur += '/';
            }
            cur += part;
            struct stat st;
            if (::stat(cur.c_str(), &st) == 0) {
                if (!S_ISDIR(st.st_mode)) {
                    return os_error("mkdir", cur, ENOTDIR);
                }
            } else if (::mkdir(cur.c_str(), static_cast<mode_t>(perm)) != 0
                       && errno != EEXIST) {
                return os_error("mkdir", cur, errno);
            }
        }
        i = next + 1;
    }
    return Error{};
}

inline Error os_remove(const std::string& path) {
    if (::remove(path.c_str()) != 0) {
        return os_error("remove", path, errno);
    }
    return Error{};
}

inline Error os_remove_all(const std::string& path);

inline Error os_remove_all_dir_fd(int parent_fd, const std::string& name,
                                  const std::string& full) {
    struct stat lst;
    if (::fstatat(parent_fd, name.c_str(), &lst, AT_SYMLINK_NOFOLLOW) != 0) {
        if (errno == ENOENT) {
            return Error{};
        }
        return os_error("lstat", full, errno);
    }
    if (!S_ISDIR(lst.st_mode)) {
        if (::unlinkat(parent_fd, name.c_str(), 0) != 0) {
            if (errno == ENOENT) {
                return Error{};
            }
            return os_error("remove", full, errno);
        }
        return Error{};
    }

    int fd = ::openat(parent_fd, name.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0) {
        if (errno == ENOENT) {
            return Error{};
        }
        if (errno == ENOTDIR || errno == ELOOP) {
            if (::unlinkat(parent_fd, name.c_str(), 0) != 0 && errno != ENOENT) {
                return os_error("remove", full, errno);
            }
            return Error{};
        }
        return os_error("open", full, errno);
    }

    DIR* dir = ::fdopendir(fd);
    if (dir == nullptr) {
        const int saved = errno;
        ::close(fd);
        return os_error("open", full, saved);
    }

    struct dirent* entry = nullptr;
    while ((entry = ::readdir(dir)) != nullptr) {
        const std::string child = entry->d_name;
        if (child == "." || child == "..") {
            continue;
        }
        const Error sub = os_remove_all_dir_fd(fd, child, full + "/" + child);
        if (!sub.is_nil()) {
            ::closedir(dir);
            return sub;
        }
    }
    ::closedir(dir); // closes fd

    if (::unlinkat(parent_fd, name.c_str(), AT_REMOVEDIR) != 0) {
        if (errno == ENOENT) {
            return Error{};
        }
        return os_error("remove", full, errno);
    }
    return Error{};
}

inline Error os_remove_all_dir(const std::string& path) {
    struct stat lst;
    if (::lstat(path.c_str(), &lst) != 0) {
        if (errno == ENOENT) {
            return Error{};
        }
        return os_error("lstat", path, errno);
    }
    if (!S_ISDIR(lst.st_mode)) {
        if (::unlink(path.c_str()) != 0) {
            if (errno == ENOENT) {
                return Error{};
            }
            return os_error("remove", path, errno);
        }
        return Error{};
    }

    int fd = ::open(path.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0) {
        if (errno == ENOENT) {
            return Error{};
        }
        if (errno == ENOTDIR || errno == ELOOP) {
            if (::unlink(path.c_str()) != 0 && errno != ENOENT) {
                return os_error("remove", path, errno);
            }
            return Error{};
        }
        return os_error("open", path, errno);
    }
    DIR* dir = ::fdopendir(fd);
    if (dir == nullptr) {
        const int saved = errno;
        ::close(fd);
        return os_error("open", path, saved);
    }
    struct dirent* entry = nullptr;
    while ((entry = ::readdir(dir)) != nullptr) {
        const std::string child = entry->d_name;
        if (child == "." || child == "..") {
            continue;
        }
        const Error sub = os_remove_all_dir_fd(fd, child, path + "/" + child);
        if (!sub.is_nil()) {
            ::closedir(dir);
            return sub;
        }
    }
    ::closedir(dir);
    if (::rmdir(path.c_str()) != 0) {
        if (errno == ENOENT) {
            return Error{};
        }
        return os_error("remove", path, errno);
    }
    return Error{};
}

inline Error os_remove_all(const std::string& path) {
    struct stat st;
    if (::lstat(path.c_str(), &st) != 0) {
        if (errno == ENOENT) {
            return Error{};
        }
        return os_error("lstat", path, errno);
    }
    if (!S_ISDIR(st.st_mode)) {
        if (::unlink(path.c_str()) != 0) {
            if (errno == ENOENT) {
                return Error{};
            }
            return os_error("remove", path, errno);
        }
        return Error{};
    }
    return os_remove_all_dir(path);
}

inline Error os_rename(const std::string& from, const std::string& to) {
    if (::rename(from.c_str(), to.c_str()) != 0) {
        return os_error("rename", from + " " + to, errno);
    }
    return Error{};
}

inline std::tuple<std::string, Error> os_getwd() {
    std::vector<char> buf(4096);
    while (::getcwd(buf.data(), buf.size()) == nullptr) {
        if (errno != ERANGE) {
            return std::make_tuple(std::string(), os_error("getwd", ".", errno));
        }
        buf.resize(buf.size() * 2);
    }
    return std::make_tuple(std::string(buf.data()), Error{});
}

inline Error os_chdir(const std::string& path) {
    if (::chdir(path.c_str()) != 0) {
        return os_error("chdir", path, errno);
    }
    return Error{};
}

inline std::string os_temp_dir() {
    std::lock_guard<std::recursive_mutex> lock(os_env_mutex());
    const char* value = std::getenv("TMPDIR");
    return value != nullptr && value[0] != '\0' ? std::string(value)
                                                : std::string("/tmp");
}

inline std::vector<std::string>& os_arg_store() {
    static std::vector<std::string> args;
    return args;
}

inline void os_set_args(int argc, char** argv) {
    std::vector<std::string>& args = os_arg_store();
    args.clear();
    int i = 0;
    while (i < argc) {
        args.push_back(std::string(argv[i]));
        i += 1;
    }
}

inline Slice<std::string> os_args() {
    const std::vector<std::string>& args = os_arg_store();
    auto buf = std::make_shared<std::vector<std::string>>(args);
    return Slice<std::string>(buf, 0, buf->size(), buf->size());
}

inline std::tuple<std::string, Error> os_hostname() {
    char buf[256];
    if (::gethostname(buf, sizeof(buf)) != 0) {
        return std::make_tuple(std::string(), new_error(os_reason(errno)));
    }
    buf[sizeof(buf) - 1] = '\0';
    return std::make_tuple(std::string(buf), Error{});
}

inline std::tuple<std::string, Error> os_user_home_dir() {
    std::lock_guard<std::recursive_mutex> lock(os_env_mutex());
    const char* home = std::getenv("HOME");
    if (home == nullptr || home[0] == '\0') {
        return std::make_tuple(std::string(),
                               new_error("$HOME is not defined"));
    }
    return std::make_tuple(std::string(home), Error{});
}

inline std::tuple<std::string, Error> os_user_cache_dir() {
    std::lock_guard<std::recursive_mutex> lock(os_env_mutex());
    const char* dir = std::getenv("XDG_CACHE_HOME");
    if (dir != nullptr && dir[0] != '\0') {
        return std::make_tuple(std::string(dir), Error{});
    }
    const char* home = std::getenv("HOME");
    if (home == nullptr || home[0] == '\0') {
        return std::make_tuple(std::string(),
                               new_error("neither $XDG_CACHE_HOME nor $HOME are defined"));
    }
    return std::make_tuple(std::string(home) + "/.cache", Error{});
}

inline std::tuple<std::string, Error> os_user_config_dir() {
    std::lock_guard<std::recursive_mutex> lock(os_env_mutex());
    const char* dir = std::getenv("XDG_CONFIG_HOME");
    if (dir != nullptr && dir[0] != '\0') {
        return std::make_tuple(std::string(dir), Error{});
    }
    const char* home = std::getenv("HOME");
    if (home == nullptr || home[0] == '\0') {
        return std::make_tuple(std::string(),
                               new_error("neither $XDG_CONFIG_HOME nor $HOME are defined"));
    }
    return std::make_tuple(std::string(home) + "/.config", Error{});
}

inline std::tuple<std::string, Error> os_executable() {
    std::vector<char> buf(4096);
    while (true) {
        const ssize_t n = ::readlink("/proc/self/exe", buf.data(),
                                     buf.size() - 1);
        if (n < 0) {
            return std::make_tuple(std::string(), new_error(os_reason(errno)));
        }
        if (static_cast<std::size_t>(n) < buf.size() - 1) {
            buf[static_cast<std::size_t>(n)] = '\0';
            return std::make_tuple(std::string(buf.data()), Error{});
        }
        buf.resize(buf.size() * 2);
    }
}

inline std::int64_t os_getppid() { return static_cast<std::int64_t>(::getppid()); }
inline std::int64_t os_getuid() { return static_cast<std::int64_t>(::getuid()); }
inline std::int64_t os_geteuid() { return static_cast<std::int64_t>(::geteuid()); }
inline std::int64_t os_getgid() { return static_cast<std::int64_t>(::getgid()); }
inline std::int64_t os_getegid() { return static_cast<std::int64_t>(::getegid()); }
inline std::int64_t os_getpagesize() { return static_cast<std::int64_t>(::getpagesize()); }

inline Error os_setenv(const std::string& key, const std::string& value) {
    if (key.empty() || key.find('=') != std::string::npos
        || key.find('\0') != std::string::npos) {
        return new_error("setenv: invalid argument");
    }
    std::lock_guard<std::recursive_mutex> lock(os_env_mutex());
    if (::setenv(key.c_str(), value.c_str(), 1) != 0) {
        const int code = errno;
        return os_error("setenv", key, code);
    }
    return Error{};
}

inline Error os_unsetenv(const std::string& key) {
    if (key.empty() || key.find('=') != std::string::npos
        || key.find('\0') != std::string::npos) {
        return new_error("unsetenv: invalid argument");
    }
    std::lock_guard<std::recursive_mutex> lock(os_env_mutex());
    if (::unsetenv(key.c_str()) != 0) {
        const int code = errno;
        return os_error("unsetenv", key, code);
    }
    return Error{};
}

inline Slice<std::string> os_environ() {
    auto buf = std::make_shared<std::vector<std::string>>();
    std::lock_guard<std::recursive_mutex> lock(os_env_mutex());
    char** entry = ::environ;
    while (entry != nullptr && *entry != nullptr) {
        buf->push_back(std::string(*entry));
        entry += 1;
    }
    return Slice<std::string>(buf, 0, buf->size(), buf->size());
}

} // namespace gocpp
#include "std/time/time.hpp"
namespace gocpp {
// os package sentinels. they carry the errno the standard library uses so
// errors.Is and os.IsNotExist recognise an os error without a second type.
// each keeps a fixed identity, so the package value compares equal to itself
// while a freshly constructed syscall error with the same errno does not.
inline Error os_err_not_exist() {
    Error e = new_sys_error("file does not exist", ENOENT);
    e.ident = -8;
    return e;
}

inline Error os_err_exist() {
    Error e = new_sys_error("file already exists", EEXIST);
    e.ident = -9;
    return e;
}

inline Error os_err_permission() {
    Error e = new_sys_error("permission denied", EACCES);
    e.ident = -10;
    return e;
}

// go's file mode bits. the high half names the kind of file, the low nine
// bits are the permission triplet, exactly as os.FileMode lays them out.
inline constexpr std::uint32_t os_mode_dir = 1u << 31;
inline constexpr std::uint32_t os_mode_symlink = 1u << 27;
inline constexpr std::uint32_t os_mode_device = 1u << 26;
inline constexpr std::uint32_t os_mode_named_pipe = 1u << 25;
inline constexpr std::uint32_t os_mode_socket = 1u << 24;
inline constexpr std::uint32_t os_mode_setuid = 1u << 23;
inline constexpr std::uint32_t os_mode_setgid = 1u << 22;
inline constexpr std::uint32_t os_mode_char_device = 1u << 21;
inline constexpr std::uint32_t os_mode_sticky = 1u << 20;
inline constexpr std::uint32_t os_mode_irregular = 1u << 19;
inline constexpr std::uint32_t os_mode_perm_bits = 0777;

inline std::uint32_t os_mode_from_stat(mode_t m) {
    std::uint32_t out = static_cast<std::uint32_t>(m & 0777);
    if (S_ISDIR(m)) {
        out |= os_mode_dir;
    }
    if (S_ISLNK(m)) {
        out |= os_mode_symlink;
    }
    if (S_ISBLK(m) || S_ISCHR(m) || S_ISFIFO(m) || S_ISSOCK(m)) {
        out |= os_mode_device;
    }
    if (S_ISCHR(m)) {
        out |= os_mode_char_device;
    }
    if (S_ISFIFO(m)) {
        out |= os_mode_named_pipe;
    }
    if (S_ISSOCK(m)) {
        out |= os_mode_socket;
    }
    if ((m & S_ISUID) != 0) {
        out |= os_mode_setuid;
    }
    if ((m & S_ISGID) != 0) {
        out |= os_mode_setgid;
    }
    if ((m & S_ISVTX) != 0) {
        out |= os_mode_sticky;
    }
    return out;
}

inline mode_t os_mode_to_stat(std::uint32_t m) {
    mode_t out = static_cast<mode_t>(m & os_mode_perm_bits);
    if ((m & os_mode_setuid) != 0) {
        out |= S_ISUID;
    }
    if ((m & os_mode_setgid) != 0) {
        out |= S_ISGID;
    }
    if ((m & os_mode_sticky) != 0) {
        out |= S_ISVTX;
    }
    return out;
}

inline bool os_mode_is_dir(std::uint32_t m) {
    return (m & os_mode_dir) != 0;
}

inline constexpr std::uint32_t os_mode_type_bits = os_mode_dir | os_mode_symlink
    | os_mode_named_pipe | os_mode_socket | os_mode_device | os_mode_char_device
    | os_mode_irregular;

inline bool os_mode_is_regular(std::uint32_t m) {
    return (m & os_mode_type_bits) == 0;
}

inline std::uint32_t os_mode_perm(std::uint32_t m) {
    return m & os_mode_perm_bits;
}

inline std::uint32_t os_mode_type(std::uint32_t m) {
    return m & os_mode_type_bits;
}

// FileMode.String follows go exactly: the type flags in bit order, then the
// nine permission characters.
inline std::string os_mode_string(std::uint32_t m) {
    static const char flags[13] = { 'd', 'a', 'l', 'T', 'L', 'D', 'p', 'S',
        'u', 'g', 'c', 't', '?' };
    std::string out;
    for (int i = 0; i < 13; i += 1) {
        if ((m & (1u << (31 - i))) != 0) {
            out.push_back(flags[i]);
        }
    }
    if (out.empty()) {
        out.push_back('-');
    }
    static const char rwx[9] = { 'r', 'w', 'x', 'r', 'w', 'x', 'r', 'w',
        'x' };
    for (int i = 0; i < 9; i += 1) {
        out.push_back((m & (1u << (8 - i))) != 0 ? rwx[i] : '-');
    }
    return out;
}

// path.Base, enough for FileInfo.Name: strip trailing separators and return
// the last element. an empty path is "." and the root stays "/".
inline std::string os_base_name(const std::string& path) {
    if (path.empty()) {
        return ".";
    }
    std::size_t end = path.size();
    while (end > 1 && path[end - 1] == '/') {
        end -= 1;
    }
    if (end == 1 && path[0] == '/') {
        return "/";
    }
    const std::size_t slash = path.rfind('/', end - 1);
    if (slash == std::string::npos) {
        return path.substr(0, end);
    }
    return path.substr(slash + 1, end - slash - 1);
}

struct OsFileInfo {
    std::string name;
    std::int64_t size = 0;
    std::uint32_t mode = 0;
    std::int64_t mod_sec = 0;
    std::int64_t mod_nsec = 0;
    bool dir = false;
};

inline OsFileInfo* os_info_from_stat(const struct stat& st,
                                     const std::string& path) {
    OsFileInfo* info = new OsFileInfo();
    info->name = os_base_name(path);
    info->size = static_cast<std::int64_t>(st.st_size);
    info->mode = os_mode_from_stat(st.st_mode);
    info->dir = S_ISDIR(st.st_mode);
#if defined(__APPLE__)
    info->mod_sec = static_cast<std::int64_t>(st.st_mtimespec.tv_sec);
    info->mod_nsec = static_cast<std::int64_t>(st.st_mtimespec.tv_nsec);
#else
    info->mod_sec = static_cast<std::int64_t>(st.st_mtim.tv_sec);
    info->mod_nsec = static_cast<std::int64_t>(st.st_mtim.tv_nsec);
#endif
    return info;
}

inline void os_info_check(const OsFileInfo* info) {
    if (info == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
}

inline std::string os_info_name(const OsFileInfo* info) {
    os_info_check(info);
    return info->name;
}

inline std::int64_t os_info_size(const OsFileInfo* info) {
    os_info_check(info);
    return info->size;
}

inline std::uint32_t os_info_mode(const OsFileInfo* info) {
    os_info_check(info);
    return info->mode;
}

inline bool os_info_is_dir(const OsFileInfo* info) {
    os_info_check(info);
    return info->dir;
}

inline GoTime os_info_mod_time(const OsFileInfo* info) {
    os_info_check(info);
    return time_make(info->mod_sec, info->mod_nsec, true);
}

struct OsDirEntry {
    std::string name;
    std::string path;
    std::uint32_t mode = 0;
    bool dir = false;
};

inline void os_entry_check(const OsDirEntry& e) { (void)e; }

inline std::string os_entry_name(const OsDirEntry& e) {
    return e.name;
}

inline bool os_entry_is_dir(const OsDirEntry& e) {
    return e.dir;
}

inline std::uint32_t os_entry_type(const OsDirEntry& e) {
    const std::uint32_t kind = os_mode_dir | os_mode_symlink | os_mode_device
        | os_mode_named_pipe | os_mode_socket | os_mode_char_device
        | os_mode_irregular;
    return e.mode & kind;
}

inline std::tuple<OsFileInfo*, Error> os_entry_info(const OsDirEntry& e) {
    struct stat st;
    // go's DirEntry.Info reports the link itself, not its target.
    if (::lstat(e.path.c_str(), &st) != 0) {
        return std::make_tuple(static_cast<OsFileInfo*>(nullptr),
                               os_error("lstat", e.path, errno));
    }
    return std::make_tuple(os_info_from_stat(st, e.path), Error{});
}

// an *os.File in go is a pointer, so the runtime hands out heap handles that
// alias one descriptor. the standard streams are singletons; closing them is
// ignored so the printing layer keeps working.
struct OsFile {
    int fd = -1;
    std::string name;
    bool closed = false;
    bool standard = false;
    // a lazily opened directory stream, kept so repeated Readdir calls
    // continue where the previous one stopped, exactly like go's dirInfo.
    DIR* dir_stream = nullptr;
};

inline OsFile* os_file_new(int fd, const std::string& name, bool standard) {
    OsFile* f = new OsFile();
    f->fd = fd;
    f->name = name;
    f->standard = standard;
    return f;
}

inline void os_file_check(const OsFile* f) {
    if (f == nullptr) {
        panic(std::string("runtime error: invalid memory address or nil "
                          "pointer dereference"));
    }
}

inline Error os_file_closed(const OsFile* f, const std::string& op) {
    return new_error(op + " " + f->name + ": file already closed");
}

inline OsFile* os_stdin() {
    static OsFile* f = os_file_new(0, "/dev/stdin", true);
    return f;
}

inline OsFile* os_stdout() {
    static OsFile* f = os_file_new(1, "/dev/stdout", true);
    return f;
}

inline OsFile* os_stderr() {
    static OsFile* f = os_file_new(2, "/dev/stderr", true);
    return f;
}

inline std::tuple<OsFile*, Error> os_open(const std::string& name) {
    const int fd = ::open(name.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) {
        return std::make_tuple(static_cast<OsFile*>(nullptr),
                               os_error("open", name, errno));
    }
    return std::make_tuple(os_file_new(fd, name, false), Error{});
}

inline std::tuple<OsFile*, Error> os_create(const std::string& name) {
    const int fd = ::open(name.c_str(), O_RDWR | O_CREAT | O_TRUNC | O_CLOEXEC,
                          0666);
    if (fd < 0) {
        return std::make_tuple(static_cast<OsFile*>(nullptr),
                               os_error("open", name, errno));
    }
    return std::make_tuple(os_file_new(fd, name, false), Error{});
}

inline std::tuple<OsFile*, Error> os_open_file(const std::string& name,
                                               std::int64_t flag,
                                               std::uint32_t perm) {
    const int fd = ::open(name.c_str(),
                          static_cast<int>(flag) | O_CLOEXEC,
                          os_mode_to_stat(perm));
    if (fd < 0) {
        return std::make_tuple(static_cast<OsFile*>(nullptr),
                               os_error("open", name, errno));
    }
    return std::make_tuple(os_file_new(fd, name, false), Error{});
}

inline std::tuple<std::int64_t, Error> os_file_read_raw(
    OsFile* f, void* data, std::size_t len) {
    os_file_check(f);
    if (f->closed) {
        return std::make_tuple(std::int64_t(0), os_file_closed(f, "read"));
    }
    if (len == 0) {
        return std::make_tuple(std::int64_t(0), Error{});
    }
    const ssize_t n = ::read(f->fd, data, len);
    if (n < 0) {
        return std::make_tuple(std::int64_t(0),
                               os_error("read", f->name, errno));
    }
    if (n == 0) {
        return std::make_tuple(std::int64_t(0), io_eof());
    }
    return std::make_tuple(static_cast<std::int64_t>(n), Error{});
}

inline std::tuple<std::int64_t, Error> os_file_read(
    OsFile* f, const Slice<std::uint8_t>& p) {
    if (p.len == 0) {
        os_file_check(f);
        if (f->closed) {
            return std::make_tuple(std::int64_t(0),
                                   os_file_closed(f, "read"));
        }
        return std::make_tuple(std::int64_t(0), Error{});
    }
    return os_file_read_raw(f, p.buf->data() + p.off, p.len);
}

inline std::tuple<std::int64_t, Error> os_file_write_raw(
    OsFile* f, const void* data, std::size_t len) {
    os_file_check(f);
    if (f->closed) {
        return std::make_tuple(std::int64_t(0), os_file_closed(f, "write"));
    }
    if (len == 0) {
        return std::make_tuple(std::int64_t(0), Error{});
    }
    if (f->standard) {
        // generated code prints through iostreams, so flush them before a
        // direct write keeps the two output paths in program order.
        std::cout.flush();
        std::cerr.flush();
    }
    const ssize_t n = ::write(f->fd, data, len);
    if (n < 0) {
        return std::make_tuple(std::int64_t(0),
                               os_error("write", f->name, errno));
    }
    if (static_cast<std::size_t>(n) < len) {
        return std::make_tuple(static_cast<std::int64_t>(n),
                               new_error("write " + f->name + ": short "
                                         "write"));
    }
    return std::make_tuple(static_cast<std::int64_t>(n), Error{});
}

inline std::tuple<std::int64_t, Error> os_file_write(
    OsFile* f, const Slice<std::uint8_t>& p) {
    if (p.len == 0) {
        os_file_check(f);
        if (f->closed) {
            return std::make_tuple(std::int64_t(0),
                                   os_file_closed(f, "write"));
        }
        return std::make_tuple(std::int64_t(0), Error{});
    }
    return os_file_write_raw(f, p.buf->data() + p.off, p.len);
}

inline std::tuple<std::int64_t, Error> os_file_write_string(
    OsFile* f, const std::string& s) {
    return os_file_write_raw(f, s.data(), s.size());
}

// ReadAt reads without moving the file offset, and reports io.EOF when the
// requested length could not be filled, matching go's os.File.ReadAt.
inline std::tuple<std::int64_t, Error> os_file_read_at(
    OsFile* f, const Slice<std::uint8_t>& p, std::int64_t off) {
    os_file_check(f);
    if (f->closed) {
        return std::make_tuple(std::int64_t(0), os_file_closed(f, "read"));
    }
    if (off < 0) {
        return std::make_tuple(std::int64_t(0),
            new_error("readat " + f->name + ": negative offset"));
    }
    if (p.len == 0) {
        return std::make_tuple(std::int64_t(0), Error{});
    }
    const ssize_t n = ::pread(f->fd, p.buf->data() + p.off, p.len,
                              static_cast<off_t>(off));
    if (n < 0) {
        return std::make_tuple(std::int64_t(0),
                               os_error("read", f->name, errno));
    }
    if (static_cast<std::size_t>(n) < p.len) {
        return std::make_tuple(static_cast<std::int64_t>(n), io_eof());
    }
    return std::make_tuple(static_cast<std::int64_t>(n), Error{});
}

// WriteAt writes without moving the file offset.
inline std::tuple<std::int64_t, Error> os_file_write_at(
    OsFile* f, const Slice<std::uint8_t>& p, std::int64_t off) {
    os_file_check(f);
    if (f->closed) {
        return std::make_tuple(std::int64_t(0), os_file_closed(f, "write"));
    }
    if (off < 0) {
        return std::make_tuple(std::int64_t(0),
            new_error("writeat " + f->name + ": negative offset"));
    }
    if (p.len == 0) {
        return std::make_tuple(std::int64_t(0), Error{});
    }
    if (f->standard) {
        std::cout.flush();
        std::cerr.flush();
    }
    const ssize_t n = ::pwrite(f->fd, p.buf->data() + p.off, p.len,
                               static_cast<off_t>(off));
    if (n < 0) {
        return std::make_tuple(std::int64_t(0),
                               os_error("write", f->name, errno));
    }
    if (static_cast<std::size_t>(n) < p.len) {
        return std::make_tuple(static_cast<std::int64_t>(n),
                               new_error("write " + f->name + ": short "
                                         "write"));
    }
    return std::make_tuple(static_cast<std::int64_t>(n), Error{});
}

inline Error os_file_close(OsFile* f) {
    os_file_check(f);
    if (f->standard) {
        return Error{};
    }
    if (f->closed) {
        return os_file_closed(f, "close");
    }
    if (f->dir_stream != nullptr) {
        ::closedir(f->dir_stream);
        f->dir_stream = nullptr;
    }
    const int rc = ::close(f->fd);
    f->closed = true;
    if (rc != 0) {
        return os_error("close", f->name, errno);
    }
    return Error{};
}

inline std::string os_file_name(const OsFile* f) {
    os_file_check(f);
    return f->name;
}

inline std::tuple<std::int64_t, Error> os_file_seek(OsFile* f,
                                                    std::int64_t offset,
                                                    std::int64_t whence) {
    os_file_check(f);
    if (f->closed) {
        return std::make_tuple(std::int64_t(0), os_file_closed(f, "seek"));
    }
    const off_t pos = ::lseek(f->fd, static_cast<off_t>(offset),
                              static_cast<int>(whence));
    if (pos < 0) {
        return std::make_tuple(std::int64_t(0),
                               os_error("seek", f->name, errno));
    }
    return std::make_tuple(static_cast<std::int64_t>(pos), Error{});
}

inline Error os_file_sync(OsFile* f) {
    os_file_check(f);
    if (f->closed) {
        return os_file_closed(f, "sync");
    }
    if (::fsync(f->fd) != 0) {
        return os_error("sync", f->name, errno);
    }
    return Error{};
}

inline Error os_file_truncate(OsFile* f, std::int64_t size) {
    os_file_check(f);
    if (f->closed) {
        return os_file_closed(f, "truncate");
    }
    if (::ftruncate(f->fd, static_cast<off_t>(size)) != 0) {
        return os_error("truncate", f->name, errno);
    }
    return Error{};
}

inline std::tuple<OsFileInfo*, Error> os_file_stat(OsFile* f) {
    os_file_check(f);
    if (f->closed) {
        return std::make_tuple(static_cast<OsFileInfo*>(nullptr),
                               os_file_closed(f, "stat"));
    }
    struct stat st;
    if (::fstat(f->fd, &st) != 0) {
        return std::make_tuple(static_cast<OsFileInfo*>(nullptr),
                               os_error("stat", f->name, errno));
    }
    return std::make_tuple(os_info_from_stat(st, f->name), Error{});
}

inline Error os_file_chmod(OsFile* f, std::uint32_t mode) {
    os_file_check(f);
    if (f->closed) {
        return os_file_closed(f, "chmod");
    }
    if (::fchmod(f->fd, os_mode_to_stat(mode)) != 0) {
        return os_error("chmod", f->name, errno);
    }
    return Error{};
}

inline std::tuple<OsFileInfo*, Error> os_stat(const std::string& name) {
    struct stat st;
    if (::stat(name.c_str(), &st) != 0) {
        return std::make_tuple(static_cast<OsFileInfo*>(nullptr),
                               os_error("stat", name, errno));
    }
    return std::make_tuple(os_info_from_stat(st, name), Error{});
}

inline std::tuple<OsFileInfo*, Error> os_lstat(const std::string& name) {
    struct stat st;
    if (::lstat(name.c_str(), &st) != 0) {
        return std::make_tuple(static_cast<OsFileInfo*>(nullptr),
                               os_error("lstat", name, errno));
    }
    return std::make_tuple(os_info_from_stat(st, name), Error{});
}

// os.ReadDir sorts entries by name, so a directory listing is deterministic.
inline std::tuple<Slice<OsDirEntry>, Error> os_read_dir(
    const std::string& name) {
    DIR* dir = ::opendir(name.c_str());
    if (dir == nullptr) {
        return std::make_tuple(Slice<OsDirEntry>(),
                               os_error("open", name, errno));
    }
    auto buf = std::make_shared<std::vector<OsDirEntry>>();
    struct dirent* ent = nullptr;
    constexpr std::size_t max_entries = 1u << 20;
    while ((ent = ::readdir(dir)) != nullptr) {
        const std::string entry_name = ent->d_name;
        if (entry_name == "." || entry_name == "..") {
            continue;
        }
        if (buf->size() >= max_entries) {
            ::closedir(dir);
            return std::make_tuple(Slice<OsDirEntry>(),
                                   new_error("readdir " + name + ": too many entries"));
        }
        OsDirEntry e;
        e.name = entry_name;
        e.path = (!name.empty() && name.back() == '/') ? name + entry_name
                                                       : name + "/" + entry_name;
        struct stat st;
        if (::fstatat(::dirfd(dir), ent->d_name, &st,
                      AT_SYMLINK_NOFOLLOW) == 0) {
            e.mode = os_mode_from_stat(st.st_mode);
        }
        e.dir = (e.mode & os_mode_dir) != 0;
        buf->push_back(e);
    }
    ::closedir(dir);
    std::sort(buf->begin(), buf->end(),
              [](const OsDirEntry& a, const OsDirEntry& b) {
                  return a.name < b.name;
              });
    return std::make_tuple(
        Slice<OsDirEntry>(buf, 0, buf->size(), buf->size()), Error{});
}

// ioutil.ReadDir returns FileInfo values sorted by name. it reads the whole
// directory, like go's os.ReadDir+Info, so callers get a stable snapshot.
inline std::tuple<Slice<OsFileInfo*>, Error> os_read_dir_info(
    const std::string& name) {
    auto rd = os_read_dir(name);
    if (!std::get<1>(rd).nil) {
        return std::make_tuple(Slice<OsFileInfo*>(), std::get<1>(rd));
    }
    Slice<OsDirEntry> entries = std::get<0>(rd);
    auto buf = std::make_shared<std::vector<OsFileInfo*>>();
    buf->reserve(entries.len);
    for (std::size_t i = 0; i < entries.len; i++) {
        auto info = os_entry_info(entries[i]);
        if (!std::get<1>(info).nil) {
            return std::make_tuple(Slice<OsFileInfo*>(), std::get<1>(info));
        }
        buf->push_back(std::get<0>(info));
    }
    return std::make_tuple(
        Slice<OsFileInfo*>(buf, 0, buf->size(), buf->size()), Error{});
}

// Readdir returns the next n entries in directory order. a positive n stops
// after n entries and reports io.EOF when the directory ends first; n <= 0
// returns everything remaining with a nil error, matching go.
inline std::tuple<Slice<OsFileInfo*>, Error> os_file_readdir(
    OsFile* f, std::int64_t n) {
    os_file_check(f);
    if (f->closed) {
        return std::make_tuple(Slice<OsFileInfo*>(),
                               os_file_closed(f, "readdirent"));
    }
    if (f->dir_stream == nullptr) {
        const int fd = ::dup(f->fd);
        if (fd < 0) {
            return std::make_tuple(Slice<OsFileInfo*>(),
                                   os_error("readdirent", f->name, errno));
        }
        DIR* d = ::fdopendir(fd);
        if (d == nullptr) {
            const int code = errno;
            ::close(fd);
            return std::make_tuple(Slice<OsFileInfo*>(),
                                   os_error("readdirent", f->name, code));
        }
        f->dir_stream = d;
    }
    DIR* d = f->dir_stream;
    auto buf = std::make_shared<std::vector<OsFileInfo*>>();
    Error err;
    constexpr std::size_t max_entries = 1u << 20;
    while (true) {
        errno = 0;
        struct dirent* ent = ::readdir(d);
        if (ent == nullptr) {
            if (errno != 0) {
                err = os_error("readdirent", f->name, errno);
            }
            break;
        }
        const std::string entry_name = ent->d_name;
        if (entry_name == "." || entry_name == "..") {
            continue;
        }
        if (n <= 0 && buf->size() >= max_entries) {
            err = new_error("readdirent " + f->name + ": too many entries");
            break;
        }
        struct stat st;
        if (::fstatat(::dirfd(d), ent->d_name, &st,
                      AT_SYMLINK_NOFOLLOW) != 0) {
            err = os_error("readdirent", f->name, errno);
            break;
        }
        buf->push_back(os_info_from_stat(st, entry_name));
        if (n > 0 && static_cast<std::int64_t>(buf->size()) >= n) {
            break;
        }
    }
    // go reports io.EOF only when the call returns no entries at all; a short
    // non-empty result ends with a nil error.
    if (n > 0 && err.nil && buf->empty()) {
        err = io_eof();
    }
    return std::make_tuple(
        Slice<OsFileInfo*>(buf, 0, buf->size(), buf->size()), err);
}

inline std::tuple<Slice<std::string>, Error> os_file_readdirnames(
    OsFile* f, std::int64_t n) {
    auto [infos, err] = os_file_readdir(f, n);
    auto names = std::make_shared<std::vector<std::string>>();
    names->reserve(infos.len);
    std::size_t i = 0;
    while (i < infos.len) {
        names->push_back(infos[i]->name);
        i += 1;
    }
    return std::make_tuple(
        Slice<std::string>(names, 0, names->size(), names->size()), err);
}

// File.ReadDir returns DirEntry values instead of FileInfo. It shares the
// persistent directory stream with Readdir and follows the same end-of-directory
// rule: a short non-empty result has a nil error.
inline std::tuple<Slice<OsDirEntry>, Error> os_file_read_dir(
    OsFile* f, std::int64_t n) {
    auto [infos, err] = os_file_readdir(f, n);
    auto buf = std::make_shared<std::vector<OsDirEntry>>();
    buf->reserve(infos.len);
    std::string base = f->name;
    while (!base.empty() && base.back() == '/') {
        base.pop_back();
    }
    std::size_t i = 0;
    while (i < infos.len) {
        OsDirEntry e;
        e.name = infos[i]->name;
        e.path = base + "/" + e.name;
        e.mode = infos[i]->mode;
        e.dir = infos[i]->dir;
        buf->push_back(e);
        i += 1;
    }
    return std::make_tuple(
        Slice<OsDirEntry>(buf, 0, buf->size(), buf->size()), err);
}

// os.IsNotExist and friends only inspect the error they are given. unlike
// errors.Is they do not follow a fmt.Errorf %w chain, which matches the go
// package's documented behaviour.
inline bool os_is_not_exist(const Error& err) {
    return err.sys == ENOENT;
}

inline bool os_is_exist(const Error& err) {
    return err.sys == EEXIST || err.sys == ENOTEMPTY;
}

inline bool os_is_permission(const Error& err) {
    return err.sys == EACCES || err.sys == EPERM;
}

inline std::string os_random_suffix() {
    static const char alphabet[] = "0123456789abcdefghijklmnopqrstuvwxyz";
    unsigned char buf[9];
    bool ok = false;
#if defined(__linux__)
    std::size_t off = 0;
    while (off < sizeof(buf)) {
        ssize_t n = -1;
#if defined(SYS_getrandom)
        n = ::syscall(SYS_getrandom, buf + off, sizeof(buf) - off, 0u);
#else
        n = -1;
        errno = ENOSYS;
#endif
        if (n < 0 && errno == EINTR) {
            continue;
        }
        if (n < 0) {
            break;
        }
        if (n == 0) {
            break;
        }
        off += static_cast<std::size_t>(n);
    }
    ok = off == sizeof(buf);
#endif
    if (!ok) {
        const int fd = ::open("/dev/urandom", O_RDONLY | O_CLOEXEC);
        if (fd >= 0) {
            std::size_t off = 0;
            while (off < sizeof(buf)) {
                const ssize_t n = ::read(fd, buf + off, sizeof(buf) - off);
                if (n < 0 && errno == EINTR) {
                    continue;
                }
                if (n <= 0) {
                    break;
                }
                off += static_cast<std::size_t>(n);
            }
            ::close(fd);
            ok = off == sizeof(buf);
        }
    }
    if (!ok) {
        const std::uint64_t mix = static_cast<std::uint64_t>(::getpid())
            ^ static_cast<std::uint64_t>(
                std::chrono::steady_clock::now().time_since_epoch().count());
        for (std::size_t i = 0; i < sizeof(buf); ++i) {
            buf[i] = static_cast<unsigned char>((mix >> ((i * 7) % 57))
                                               ^ (mix >> i));
        }
    }
    std::string out;
    for (int i = 0; i < 9; i += 1) {
        out.push_back(alphabet[buf[static_cast<std::size_t>(i)] % 36]);
    }
    return out;
}

inline std::string os_temp_pattern(const std::string& pattern) {
    std::string name = pattern.empty() ? std::string("tmp") : pattern;
    const std::size_t star = name.rfind('*');
    const std::string suffix = os_random_suffix();
    if (star == std::string::npos) {
        return name + suffix;
    }
    return name.substr(0, star) + suffix + name.substr(star + 1);
}

inline std::tuple<std::string, Error> os_mkdir_temp(
    const std::string& dir, const std::string& pattern) {
    const std::string base = dir.empty() ? os_temp_dir() : dir;
    for (int attempt = 0; attempt < 10000; attempt += 1) {
        const std::string path = base + "/" + os_temp_pattern(pattern);
        if (::mkdir(path.c_str(), 0700) == 0) {
            return std::make_tuple(path, Error{});
        }
        if (errno != EEXIST) {
            return std::make_tuple(std::string(),
                                   os_error("mkdir", path, errno));
        }
    }
    return std::make_tuple(std::string(),
                           new_error("mkdirtemp " + base
                                     + ": too many collisions"));
}

inline std::tuple<OsFile*, Error> os_create_temp(
    const std::string& dir, const std::string& pattern) {
    const std::string base = dir.empty() ? os_temp_dir() : dir;
    for (int attempt = 0; attempt < 10000; attempt += 1) {
        const std::string path = base + "/" + os_temp_pattern(pattern);
        const int fd = ::open(path.c_str(),
                              O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
        if (fd >= 0) {
            return std::make_tuple(os_file_new(fd, path, false), Error{});
        }
        if (errno != EEXIST) {
            return std::make_tuple(static_cast<OsFile*>(nullptr),
                                   os_error("open", path, errno));
        }
    }
    return std::make_tuple(static_cast<OsFile*>(nullptr),
                           new_error("createtemp " + base
                                     + ": too many collisions"));
}

// io and bufio. the subset models concrete sources and sinks instead of the
// full io.Reader interface, so every call resolves to the overload that
// matches the static type. byte counts and error values follow go.

} // namespace gocpp

#endif // GOCPP_STD_OS_OS_HPP
