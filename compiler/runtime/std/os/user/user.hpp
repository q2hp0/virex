#pragma once

#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <cerrno>
#include <grp.h>
#include <pwd.h>
#include <string>
#include <sys/types.h>
#include <tuple>
#include <unistd.h>
#include <vector>

namespace gocpp {

struct GoUser {
    std::string Uid;
    std::string Gid;
    std::string Username;
    std::string Name;
    std::string HomeDir;
};

struct GoGroup {
    std::string Gid;
    std::string Name;
};

inline std::string user_gecos_name(const char* gecos) {
    if (gecos == nullptr) return std::string();
    std::string g(gecos);
    std::size_t comma = g.find(',');
    if (comma != std::string::npos) g = g.substr(0, comma);
    return g;
}

inline GoUser* user_from_passwd(const struct passwd& pw) {
    auto* u = new GoUser();
    u->Uid = std::to_string(static_cast<long long>(pw.pw_uid));
    u->Gid = std::to_string(static_cast<long long>(pw.pw_gid));
    u->Username = pw.pw_name ? std::string(pw.pw_name) : std::string();
    u->Name = user_gecos_name(pw.pw_gecos);
    u->HomeDir = pw.pw_dir ? std::string(pw.pw_dir) : std::string();
    return u;
}

inline GoGroup* user_from_group(const struct group& gr) {
    auto* g = new GoGroup();
    g->Gid = std::to_string(static_cast<long long>(gr.gr_gid));
    g->Name = gr.gr_name ? std::string(gr.gr_name) : std::string();
    return g;
}

inline std::tuple<GoUser*, Error> user_lookup_id(const std::string& uidstr) {
    char* end = nullptr;
    errno = 0;
    long long val = std::strtoll(uidstr.c_str(), &end, 10);
    if (end == uidstr.c_str() || *end != '\0' || errno != 0 || val < 0) {
        return std::make_tuple(static_cast<GoUser*>(nullptr),
                               new_error(std::string("user: unknown userid ") + uidstr));
    }
    uid_t uid = static_cast<uid_t>(val);
    long buflen = ::sysconf(_SC_GETPW_R_SIZE_MAX);
    if (buflen < 0) buflen = 16384;
    std::vector<char> buf(static_cast<std::size_t>(buflen));
    struct passwd pwd;
    struct passwd* result = nullptr;
    int err = 0;
    while (true) {
        err = ::getpwuid_r(uid, &pwd, buf.data(), buf.size(), &result);
        if (err == ERANGE) {
            buf.resize(buf.size() * 2);
            if (buf.size() > (1u << 24)) break;
            continue;
        }
        break;
    }
    if (err != 0 || result == nullptr) {
        return std::make_tuple(static_cast<GoUser*>(nullptr),
                               new_error(std::string("user: unknown userid ") + uidstr));
    }
    return std::make_tuple(user_from_passwd(*result), Error{});
}

inline std::tuple<GoUser*, Error> user_lookup(const std::string& username) {
    long buflen = ::sysconf(_SC_GETPW_R_SIZE_MAX);
    if (buflen < 0) buflen = 16384;
    std::vector<char> buf(static_cast<std::size_t>(buflen));
    struct passwd pwd;
    struct passwd* result = nullptr;
    int err = 0;
    while (true) {
        err = ::getpwnam_r(username.c_str(), &pwd, buf.data(), buf.size(), &result);
        if (err == ERANGE) {
            buf.resize(buf.size() * 2);
            if (buf.size() > (1u << 24)) break;
            continue;
        }
        break;
    }
    if (err != 0 || result == nullptr) {
        return std::make_tuple(static_cast<GoUser*>(nullptr),
                               new_error(std::string("user: unknown user ") + username));
    }
    return std::make_tuple(user_from_passwd(*result), Error{});
}

inline std::tuple<GoUser*, Error> user_current() {
    return user_lookup_id(std::to_string(static_cast<long long>(::getuid())));
}

inline std::tuple<GoGroup*, Error> user_lookup_group_id(const std::string& gidstr) {
    char* end = nullptr;
    errno = 0;
    long long val = std::strtoll(gidstr.c_str(), &end, 10);
    if (end == gidstr.c_str() || *end != '\0' || errno != 0 || val < 0) {
        return std::make_tuple(static_cast<GoGroup*>(nullptr),
                               new_error(std::string("group: unknown groupid ") + gidstr));
    }
    gid_t gid = static_cast<gid_t>(val);
    long buflen = ::sysconf(_SC_GETGR_R_SIZE_MAX);
    if (buflen < 0) buflen = 16384;
    std::vector<char> buf(static_cast<std::size_t>(buflen));
    struct group grp;
    struct group* result = nullptr;
    int err = 0;
    while (true) {
        err = ::getgrgid_r(gid, &grp, buf.data(), buf.size(), &result);
        if (err == ERANGE) {
            buf.resize(buf.size() * 2);
            if (buf.size() > (1u << 24)) break;
            continue;
        }
        break;
    }
    if (err != 0 || result == nullptr) {
        return std::make_tuple(static_cast<GoGroup*>(nullptr),
                               new_error(std::string("group: unknown groupid ") + gidstr));
    }
    return std::make_tuple(user_from_group(*result), Error{});
}

inline std::tuple<GoGroup*, Error> user_lookup_group(const std::string& name) {
    long buflen = ::sysconf(_SC_GETGR_R_SIZE_MAX);
    if (buflen < 0) buflen = 16384;
    std::vector<char> buf(static_cast<std::size_t>(buflen));
    struct group grp;
    struct group* result = nullptr;
    int err = 0;
    while (true) {
        err = ::getgrnam_r(name.c_str(), &grp, buf.data(), buf.size(), &result);
        if (err == ERANGE) {
            buf.resize(buf.size() * 2);
            if (buf.size() > (1u << 24)) break;
            continue;
        }
        break;
    }
    if (err != 0 || result == nullptr) {
        return std::make_tuple(static_cast<GoGroup*>(nullptr),
                               new_error(std::string("group: unknown group ") + name));
    }
    return std::make_tuple(user_from_group(*result), Error{});
}

} // namespace gocpp
