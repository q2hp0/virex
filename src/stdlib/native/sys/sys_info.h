#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace virex {
namespace sysx {

struct system_info {
    std::string sysname;
    std::string nodename;
    std::string release;
    std::string version;
    std::string machine;
};

bool hostname(std::string& out);
bool uname(system_info& out);
bool cwd(std::string& out);
bool which(const std::string& program, std::string& out, bool allow_env = true);
bool loadavg(double& one, double& five, double& fifteen);
std::int64_t processor_count();
std::int64_t uptime_seconds();
bool memory(std::int64_t& total, std::int64_t& free_bytes,
            std::int64_t& available);

} // namespace sysx
} // namespace virex
