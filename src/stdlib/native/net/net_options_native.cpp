#include "stdlib/native/net/net_options_native.h"

#include "stdlib/native/net/net_native.h"
#include "stdlib/native/native_util.h"

#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>

#include <cerrno>
#include <cstdint>
#include <string>

namespace virex {

namespace {

using native::fail_errno;
using native::text;
using native::want_int;
using native::want_text;

int want_fd(native_context& ctx, value v, const char* what) {
    const std::int64_t handle = want_int(ctx, v, what);
    int fd = -1;
    if (!net_detail::fd_of(static_cast<int>(handle), fd)) {
        throw vm_error(std::string(what) + ": unknown socket handle", ctx.pc);
    }
    return fd;
}

int want_flag(native_context& ctx, value v, const char* what) {
    const std::int64_t flag = want_int(ctx, v, what);
    if (flag != 0 && flag != 1) {
        throw vm_error(std::string(what) + " expects 0 or 1", ctx.pc);
    }
    return static_cast<int>(flag);
}

void set_flag(native_context& ctx, const value* args, const char* what,
              int level, int option) {
    if (!ctx.allow_net) {
        throw vm_error(std::string(what) + " is disabled by sandbox policy", ctx.pc, "security");
    }
    const int fd = want_fd(ctx, args[0], what);
    const int flag = want_flag(ctx, args[1], what);
    if (::setsockopt(fd, level, option, &flag, sizeof(flag)) != 0) {
        fail_errno(ctx, what, errno);
    }
}

value n_shutdown(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_net) {
        throw vm_error("net_shutdown is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    const int fd = want_fd(ctx, args[0], "net_shutdown");
    const std::string how = want_text(ctx, args[1], "net_shutdown");
    int mode = 0;
    if (how == "read") {
        mode = SHUT_RD;
    } else if (how == "write") {
        mode = SHUT_WR;
    } else if (how == "both") {
        mode = SHUT_RDWR;
    } else {
        throw vm_error("net_shutdown expects \"read\", \"write\" or \"both\"",
                       ctx.pc);
    }
    if (::shutdown(fd, mode) != 0) {
        fail_errno(ctx, "net_shutdown", errno);
    }
    return null_value;
}

value n_fd(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_net) {
        throw vm_error("net_fd is disabled by sandbox policy", ctx.pc, "security");
    }
    return make_int(want_fd(ctx, args[0], "net_fd"));
}

value n_socket_type(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_net) {
        throw vm_error("net_socket_type is disabled by sandbox policy", ctx.pc, "security");
    }
    const std::int64_t handle = want_int(ctx, args[0], "net_socket_type");
    int kind = 0;
    if (!net_detail::kind_of(static_cast<int>(handle), kind)) {
        throw vm_error("net_socket_type: unknown socket handle", ctx.pc);
    }
    if (kind == 0) {
        return text(ctx, "listener");
    }
    if (kind == 2) {
        return text(ctx, "datagram");
    }
    return text(ctx, "stream");
}

value n_is_open(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_net) {
        throw vm_error("net_is_open is disabled by sandbox policy", ctx.pc, "security");
    }
    int fd = -1;
    return make_int(
        net_detail::fd_of(static_cast<int>(want_int(ctx, args[0],
                                                   "net_is_open")),
                          fd)
            ? 1
            : 0);
}

value n_nodelay(native_context& ctx, const value* args, std::size_t) {
    set_flag(ctx, args, "net_nodelay", IPPROTO_TCP, TCP_NODELAY);
    return null_value;
}

value n_keepalive(native_context& ctx, const value* args, std::size_t) {
    set_flag(ctx, args, "net_keepalive", SOL_SOCKET, SO_KEEPALIVE);
    return null_value;
}

value n_reuseaddr(native_context& ctx, const value* args, std::size_t) {
    set_flag(ctx, args, "net_reuseaddr", SOL_SOCKET, SO_REUSEADDR);
    return null_value;
}

timeval timeval_of(std::int64_t ms) {
    timeval tv{};
    tv.tv_sec = static_cast<time_t>(ms / 1000);
    tv.tv_usec = static_cast<suseconds_t>((ms % 1000) * 1000);
    return tv;
}

std::int64_t want_ms(native_context& ctx, value v, const char* what) {
    const std::int64_t ms = want_int(ctx, v, what);
    if (ms < 0 || ms > 24 * 60 * 60 * 1000) {
        throw vm_error(std::string(what) + " expects 0 to 86400000 ms", ctx.pc);
    }
    return ms;
}

void set_timeout(native_context& ctx, const value* args, const char* what,
                 int option) {
    if (!ctx.allow_net) {
        throw vm_error(std::string(what) + " is disabled by sandbox policy", ctx.pc, "security");
    }
    const int fd = want_fd(ctx, args[0], what);
    const timeval tv = timeval_of(want_ms(ctx, args[1], what));
    if (::setsockopt(fd, SOL_SOCKET, option, &tv, sizeof(tv)) != 0) {
        fail_errno(ctx, what, errno);
    }
}

value n_recv_timeout(native_context& ctx, const value* args, std::size_t) {
    set_timeout(ctx, args, "net_recv_timeout", SO_RCVTIMEO);
    return null_value;
}

value n_send_timeout(native_context& ctx, const value* args, std::size_t) {
    set_timeout(ctx, args, "net_send_timeout", SO_SNDTIMEO);
    return null_value;
}

value buffer_option(native_context& ctx, const value* args, std::size_t argc,
                    const char* what, int option) {
    if (!ctx.allow_net) {
        throw vm_error(std::string(what) + " is disabled by sandbox policy", ctx.pc, "security");
    }
    const int fd = want_fd(ctx, args[0], what);
    if (argc < 2) {
        int current = 0;
        socklen_t length = sizeof(current);
        if (::getsockopt(fd, SOL_SOCKET, option, &current, &length) != 0) {
            fail_errno(ctx, what, errno);
        }
        return make_int(current);
    }
    const std::int64_t bytes = want_int(ctx, args[1], what);
    if (bytes < 0 || bytes > 64 * 1024 * 1024) {
        throw vm_error(std::string(what) + " expects 0 to 67108864 bytes",
                       ctx.pc);
    }
    const int size = static_cast<int>(bytes);
    if (::setsockopt(fd, SOL_SOCKET, option, &size, sizeof(size)) != 0) {
        fail_errno(ctx, what, errno);
    }
    return null_value;
}

value n_recv_buffer(native_context& ctx, const value* args, std::size_t argc) {
    return buffer_option(ctx, args, argc, "net_recv_buffer", SO_RCVBUF);
}

value n_send_buffer(native_context& ctx, const value* args, std::size_t argc) {
    return buffer_option(ctx, args, argc, "net_send_buffer", SO_SNDBUF);
}

value n_error(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_net) {
        throw vm_error("net_error is disabled by sandbox policy", ctx.pc, "security");
    }
    const int fd = want_fd(ctx, args[0], "net_error");
    int pending = 0;
    socklen_t length = sizeof(pending);
    if (::getsockopt(fd, SOL_SOCKET, SO_ERROR, &pending, &length) != 0) {
        fail_errno(ctx, "net_error", errno);
    }
    return make_int(pending);
}

} // namespace

const native_entry net_options_native_table[] = {
    {"net_shutdown", 2, n_shutdown},
    {"net_fd", 1, n_fd},
    {"net_socket_type", 1, n_socket_type},
    {"net_is_open", 1, n_is_open},
    {"net_nodelay", 2, n_nodelay},
    {"net_keepalive", 2, n_keepalive},
    {"net_reuseaddr", 2, n_reuseaddr},
    {"net_recv_timeout", 2, n_recv_timeout},
    {"net_send_timeout", 2, n_send_timeout},
    {"net_recv_buffer", 1, n_recv_buffer, 1, 2},
    {"net_send_buffer", 1, n_send_buffer, 1, 2},
    {"net_error", 1, n_error},
};

const std::size_t net_options_native_count =
    sizeof(net_options_native_table) /
    sizeof(net_options_native_table[0]);

} // namespace virex
