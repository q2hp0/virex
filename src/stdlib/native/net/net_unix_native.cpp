#include "stdlib/native/net/net_unix_native.h"

#include "stdlib/native/net/net_native.h"
#include "stdlib/native/native_util.h"

#include <fcntl.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include <cerrno>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace virex {

namespace {

using native::fail_errno;
using native::list;
using native::text;
using native::want_text;

void cloexec(int fd) {
    int flags = ::fcntl(fd, F_GETFD);
    if (flags >= 0) {
        ::fcntl(fd, F_SETFD, flags | FD_CLOEXEC);
    }
}

sockaddr_un address_of(const std::string& path, native_context& ctx,
                       const char* what) {
    if (path.empty()) {
        throw vm_error(std::string(what) + " expects a non empty path", ctx.pc);
    }
    sockaddr_un address{};
    address.sun_family = AF_UNIX;
    if (path.size() >= sizeof(address.sun_path)) {
        throw vm_error(std::string(what) + ": path is too long for a unix "
                                         "socket",
                       ctx.pc);
    }
    std::memcpy(address.sun_path, path.data(), path.size());
    return address;
}

value n_unix_listen(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_net) {
        throw vm_error("net_unix_listen is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    const std::string path = want_text(ctx, args[0], "net_unix_listen");
    const sockaddr_un address = address_of(path, ctx, "net_unix_listen");

    const int fd = ::socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) {
        fail_errno(ctx, "net_unix_listen", errno);
    }
    cloexec(fd);
    if (::bind(fd, reinterpret_cast<const sockaddr*>(&address),
               sizeof(address)) != 0 ||
        ::listen(fd, 128) != 0) {
        const int error = errno;
        ::close(fd);
        fail_errno(ctx, "net_unix_listen", error);
    }
    return make_int(net_detail::register_fd(fd, 0));
}

value n_unix_connect(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_net) {
        throw vm_error("net_unix_connect is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    const std::string path = want_text(ctx, args[0], "net_unix_connect");
    const sockaddr_un address = address_of(path, ctx, "net_unix_connect");

    const int fd = ::socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) {
        fail_errno(ctx, "net_unix_connect", errno);
    }
    cloexec(fd);
    int rc = 0;
    do {
        rc = ::connect(fd, reinterpret_cast<const sockaddr*>(&address),
                       sizeof(address));
    } while (rc != 0 && errno == EINTR);
    if (rc != 0) {
        const int error = errno;
        ::close(fd);
        fail_errno(ctx, "net_unix_connect", error);
    }
    return make_int(net_detail::register_fd(fd, 1));
}

value n_unix_pair(native_context& ctx, const value*, std::size_t) {
    if (!ctx.allow_net) {
        throw vm_error("net_unix_pair is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    int fds[2] = {-1, -1};
    if (::socketpair(AF_UNIX, SOCK_STREAM, 0, fds) != 0) {
        fail_errno(ctx, "net_unix_pair", errno);
    }
    cloexec(fds[0]);
    cloexec(fds[1]);
    std::vector<value> out{
        make_int(net_detail::register_fd(fds[0], 1)),
        make_int(net_detail::register_fd(fds[1], 1)),
    };
    return list(ctx, out);
}

value n_unix_address(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_net) {
        throw vm_error("net_unix_address is disabled by sandbox policy", ctx.pc, "security");
    }
    const std::int64_t handle = native::want_int(ctx, args[0],
                                                 "net_unix_address");
    int fd = -1;
    if (!net_detail::fd_of(static_cast<int>(handle), fd)) {
        throw vm_error("net_unix_address: unknown socket handle", ctx.pc);
    }
    sockaddr_un address{};
    socklen_t length = sizeof(address);
    if (::getsockname(fd, reinterpret_cast<sockaddr*>(&address), &length) != 0) {
        fail_errno(ctx, "net_unix_address", errno);
    }
    if (address.sun_family != AF_UNIX) {
        return text(ctx, std::string());
    }
    return text(ctx, std::string(address.sun_path));
}

} // namespace

const native_entry net_unix_native_table[] = {
    {"net_unix_listen", 1, n_unix_listen},
    {"net_unix_connect", 1, n_unix_connect},
    {"net_unix_pair", 0, n_unix_pair},
    {"net_unix_address", 1, n_unix_address},
};

const std::size_t net_unix_native_count =
    sizeof(net_unix_native_table) / sizeof(net_unix_native_table[0]);

} // namespace virex
