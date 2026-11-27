#include "stdlib/native/sys/sys_info.h"

#include <sys/stat.h>
#include <sys/utsname.h>
#include <unistd.h>

#ifdef __linux__
#include <sys/sysinfo.h>
#endif

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace virex {
namespace sysx {

bool hostname(std::string& out) {
    std::vector<char> buffer(256);
    while (::gethostname(buffer.data(), buffer.size()) != 0) {
        if (errno != ENAMETOOLONG || buffer.size() > 65536) {
            return false;
        }
        buffer.resize(buffer.size() * 2);
    }
    buffer.back() = '\0';
    out.assign(buffer.data());
    return true;
}

bool uname(system_info& out) {
    struct utsname info {};
    if (::uname(&info) != 0) {
        return false;
    }
    out.sysname = info.sysname;
    out.nodename = info.nodename;
    out.release = info.release;
    out.version = info.version;
    out.machine = info.machine;
    return true;
}

bool cwd(std::string& out) {
    std::vector<char> buffer(1024);
    while (::getcwd(buffer.data(), buffer.size()) == nullptr) {
        if (errno != ERANGE || buffer.size() > 1024 * 1024) {
            return false;
        }
        buffer.resize(buffer.size() * 2);
    }
    out.assign(buffer.data());
    return true;
}

bool which(const std::string& program, std::string& out, bool allow_env) {
    if (program.empty()) {
        return false;
    }
    if (program.find('/') != std::string::npos) {
        if (::access(program.c_str(), X_OK) == 0) {
            out = program;
            return true;
        }
        return false;
    }

    const char* path = allow_env ? std::getenv("PATH") : nullptr;
    const std::string search = path != nullptr ? path : "/usr/local/bin:/usr/bin:/bin";
    std::size_t at = 0;
    while (at <= search.size()) {
        const std::size_t colon = search.find(':', at);
        const std::string dir =
            search.substr(at, colon == std::string::npos ? std::string::npos
                                                         : colon - at);
        if (!dir.empty()) {
            const std::string candidate = dir + "/" + program;
            struct stat st {};
            if (::stat(candidate.c_str(), &st) == 0 && S_ISREG(st.st_mode) &&
                ::access(candidate.c_str(), X_OK) == 0) {
                out = candidate;
                return true;
            }
        }
        if (colon == std::string::npos) {
            break;
        }
        at = colon + 1;
    }
    return false;
}

bool loadavg(double& one, double& five, double& fifteen) {
    double values[3] = {0.0, 0.0, 0.0};
    if (::getloadavg(values, 3) != 3) {
        return false;
    }
    one = values[0];
    five = values[1];
    fifteen = values[2];
    return true;
}

std::int64_t processor_count() {
    const long count = ::sysconf(_SC_NPROCESSORS_ONLN);
    return count > 0 ? static_cast<std::int64_t>(count) : 1;
}

std::int64_t uptime_seconds() {
#ifdef __linux__
    struct sysinfo info {};
    if (::sysinfo(&info) != 0) {
        return -1;
    }
    return static_cast<std::int64_t>(info.uptime);
#else
    return -1;
#endif
}

bool memory(std::int64_t& total, std::int64_t& free_bytes,
            std::int64_t& available) {
#ifdef __linux__
    struct sysinfo info {};
    if (::sysinfo(&info) != 0) {
        return false;
    }
    const std::uint64_t unit = info.mem_unit == 0 ? 1 : info.mem_unit;
    total = static_cast<std::int64_t>(
        static_cast<std::uint64_t>(info.totalram) * unit);
    free_bytes = static_cast<std::int64_t>(
        static_cast<std::uint64_t>(info.freeram) * unit);
    const std::uint64_t usable =
        static_cast<std::uint64_t>(info.freeram) +
        static_cast<std::uint64_t>(info.bufferram);
    available = static_cast<std::int64_t>(usable * unit);
    return true;
#else
    total = 0;
    free_bytes = 0;
    available = 0;
    return false;
#endif
}

} // namespace sysx
} // namespace virex
