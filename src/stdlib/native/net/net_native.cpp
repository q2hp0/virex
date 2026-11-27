#include "stdlib/native/net/net_native.h"

#include "common/error.h"
#include "gc/heap/heap.h"

#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include <cerrno>
#include <cstdint>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace virex {

namespace {

enum class net_kind { listener, stream, datagram };

struct net_socket {
    int fd = -1;
    net_kind kind = net_kind::stream;
    // bytes pulled off the wire but not handed to a script yet. line reads
    // need this because a non blocking socket may deliver half a line.
    std::string pending;
};

std::mutex& registry_lock() {
    static std::mutex lock;
    return lock;
}

std::unordered_map<int, net_socket>& registry() {
    static std::unordered_map<int, net_socket> sockets;
    return sockets;
}

int register_socket(int fd, net_kind kind) {
    std::lock_guard<std::mutex> guard(registry_lock());
    static int next = 1;
    while (registry().count(next) != 0) {
        ++next;
        if (next <= 0) {
            next = 1;
        }
    }
    int handle = next++;
    registry()[handle] = net_socket{fd, kind, {}};
    return handle;
}

[[noreturn]] void fail_errno(native_context& ctx, const char* what,
                             int error) {
    throw vm_error(std::string(what) + ": " + std::strerror(error), ctx.pc,
                   "os", "runtime", error);
}

bool would_block(int error) {
    return error == EAGAIN || error == EWOULDBLOCK;
}

std::string want_text(native_context& ctx, value v, const char* what) {
    object_header* o = ctx.h.object_of(v);
    if (o == nullptr || o->kind != obj_kind::string) {
        throw vm_error(std::string(what) + " expects a string", ctx.pc);
    }
    return std::string(string_data(o), o->length);
}

std::int64_t want_int(native_context& ctx, value v, const char* what) {
    if (!is_int(v)) {
        throw vm_error(std::string(what) + " expects an int", ctx.pc);
    }
    return int_of(v);
}

value make_text(native_context& ctx, const std::string& text) {
    return make_obj(ctx.h.alloc_string(text.data(), text.size()));
}

const char* kind_name(net_kind kind) {
    switch (kind) {
    case net_kind::listener:
        return "a listening socket";
    case net_kind::stream:
        return "a connected socket";
    case net_kind::datagram:
        return "a udp socket";
    }
    return "a socket";
}

net_socket want_socket(native_context& ctx, value v, net_kind expected,
                       const char* what) {
    std::int64_t handle = want_int(ctx, v, what);
    if (handle <= 0) {
        throw vm_error(std::string(what) + ": unknown socket handle", ctx.pc);
    }
    std::lock_guard<std::mutex> guard(registry_lock());
    auto it = registry().find(static_cast<int>(handle));
    if (it == registry().end()) {
        throw vm_error(std::string(what) + ": unknown socket handle " +
                           std::to_string(handle),
                       ctx.pc);
    }
    if (it->second.kind != expected) {
        throw vm_error(std::string(what) + " expects " + kind_name(expected),
                       ctx.pc);
    }
    return it->second;
}

net_socket want_any_socket(native_context& ctx, value v, const char* what) {
    std::int64_t handle = want_int(ctx, v, what);
    if (handle <= 0) {
        throw vm_error(std::string(what) + ": unknown socket handle", ctx.pc);
    }
    std::lock_guard<std::mutex> guard(registry_lock());
    auto it = registry().find(static_cast<int>(handle));
    if (it == registry().end()) {
        throw vm_error(std::string(what) + ": unknown socket handle " +
                           std::to_string(handle),
                       ctx.pc);
    }
    return it->second;
}

int take_socket(native_context& ctx, value v, const char* what) {
    std::int64_t handle = want_int(ctx, v, what);
    if (handle <= 0) {
        throw vm_error(std::string(what) + ": unknown socket handle", ctx.pc);
    }
    std::lock_guard<std::mutex> guard(registry_lock());
    auto it = registry().find(static_cast<int>(handle));
    if (it == registry().end()) {
        throw vm_error(std::string(what) + ": unknown socket handle " +
                           std::to_string(handle),
                       ctx.pc);
    }
    int fd = it->second.fd;
    registry().erase(it);
    return fd;
}

object_header* want_list(native_context& ctx, value v, const char* what) {
    object_header* o = ctx.h.object_of(v);
    if (o == nullptr || o->kind != obj_kind::list) {
        throw vm_error(std::string(what) + " expects a list", ctx.pc);
    }
    return o;
}

bool socket_nonblocking(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    return flags >= 0 && (flags & O_NONBLOCK) != 0;
}

std::size_t pending_size(int handle) {
    std::lock_guard<std::mutex> guard(registry_lock());
    auto it = registry().find(handle);
    return it == registry().end() ? 0 : it->second.pending.size();
}

void pending_add(int handle, const char* data, std::size_t count) {
    std::lock_guard<std::mutex> guard(registry_lock());
    auto it = registry().find(handle);
    if (it != registry().end()) {
        it->second.pending.append(data, count);
    }
}

void pending_prepend(int handle, const std::string& data) {
    if (data.empty()) {
        return;
    }
    std::lock_guard<std::mutex> guard(registry_lock());
    auto it = registry().find(handle);
    if (it != registry().end()) {
        it->second.pending.insert(0, data);
    }
}

std::string pending_take(int handle, std::size_t count) {
    std::lock_guard<std::mutex> guard(registry_lock());
    auto it = registry().find(handle);
    if (it == registry().end() || it->second.pending.empty()) {
        return std::string();
    }
    std::string& buffer = it->second.pending;
    const std::size_t take = buffer.size() < count ? buffer.size() : count;
    std::string out = buffer.substr(0, take);
    buffer.erase(0, take);
    return out;
}

value make_handle_list(native_context& ctx, const std::vector<int>& handles) {
    object_header* list = ctx.h.alloc_list(handles.size());
    value* items = list_data(list);
    for (std::size_t i = 0; i < handles.size(); ++i) {
        items[i] = make_int(handles[i]);
    }
    return make_obj(list);
}

int want_port(native_context& ctx, value v, const char* what) {
    std::int64_t port = want_int(ctx, v, what);
    if (port < 0 || port > 65535) {
        throw vm_error(std::string(what) + " expects a port between 0 and 65535",
                       ctx.pc);
    }
    return static_cast<int>(port);
}

struct resolved_addresses {
    addrinfo* head = nullptr;

    resolved_addresses() = default;
    resolved_addresses(const resolved_addresses&) = delete;
    resolved_addresses& operator=(const resolved_addresses&) = delete;
    resolved_addresses(resolved_addresses&& other) noexcept
        : head(other.head) {
        other.head = nullptr;
    }
    resolved_addresses& operator=(resolved_addresses&& other) noexcept {
        if (this != &other) {
            if (head != nullptr) {
                freeaddrinfo(head);
            }
            head = other.head;
            other.head = nullptr;
        }
        return *this;
    }
    ~resolved_addresses() {
        if (head != nullptr) {
            freeaddrinfo(head);
        }
    }
};

resolved_addresses resolve(native_context& ctx, const std::string& host,
                           int port, int socktype, bool passive,
                           const char* what) {
    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = socktype;
    hints.ai_flags = passive ? AI_PASSIVE : 0;

    resolved_addresses out;
    std::string service = std::to_string(port);
    int rc = getaddrinfo(host.empty() ? nullptr : host.c_str(), service.c_str(),
                         &hints, &out.head);
    if (rc != 0) {
        throw vm_error(std::string(what) + ": " + gai_strerror(rc), ctx.pc);
    }
    return out;
}

void mark_cloexec(int fd) {
    int flags = fcntl(fd, F_GETFD);
    if (flags >= 0) {
        fcntl(fd, F_SETFD, flags | FD_CLOEXEC);
    }
}

int bind_socket(native_context& ctx, const std::string& host, int port,
                int socktype, net_kind kind, const char* what) {
    resolved_addresses list =
        resolve(ctx, host, port, socktype, true, what);
    int last_error = 0;
    for (const addrinfo* ai = list.head; ai != nullptr; ai = ai->ai_next) {
        int fd = ::socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
        if (fd < 0) {
            last_error = errno;
            continue;
        }
        mark_cloexec(fd);
        int one = 1;
        setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
        if (::bind(fd, ai->ai_addr, ai->ai_addrlen) == 0) {
            if (kind != net_kind::listener || ::listen(fd, 128) == 0) {
                return register_socket(fd, kind);
            }
        }
        last_error = errno;
        ::close(fd);
    }
    if (last_error == 0) {
        last_error = EADDRNOTAVAIL;
    }
    fail_errno(ctx, what, last_error);
}

std::string numeric_host(const sockaddr* address, socklen_t length) {
    char host[NI_MAXHOST];
    if (getnameinfo(address, length, host, sizeof(host), nullptr, 0,
                    NI_NUMERICHOST) != 0) {
        return std::string();
    }
    return std::string(host);
}

int address_port(const sockaddr* address) {
    if (address->sa_family == AF_INET) {
        return ntohs(reinterpret_cast<const sockaddr_in*>(address)->sin_port);
    }
    if (address->sa_family == AF_INET6) {
        return ntohs(reinterpret_cast<const sockaddr_in6*>(address)->sin6_port);
    }
    return 0;
}

// address_of returns the local or peer address of a socket as [host, port],
// which saves callers from guessing how getsockname shaped its bytes
value address_of(native_context& ctx, const net_socket& socket, bool peer,
                 const char* what) {
    sockaddr_storage storage{};
    socklen_t length = sizeof(storage);
    int rc = peer ? getpeername(socket.fd, reinterpret_cast<sockaddr*>(&storage),
                                &length)
                  : getsockname(socket.fd, reinterpret_cast<sockaddr*>(&storage),
                                &length);
    if (rc != 0) {
        fail_errno(ctx, what, errno);
    }
    const sockaddr* address = reinterpret_cast<const sockaddr*>(&storage);
    std::string host = numeric_host(address, length);
    int port = address_port(address);

    object_header* list = ctx.h.alloc_list(2);
    value* items = list_data(list);
    items[0] = make_text(ctx, host);
    items[1] = make_int(port);
    return make_obj(list);
}

// tcp

value n_listen(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_net) {
        throw vm_error("net_listen is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    std::string host = want_text(ctx, args[0], "net_listen");
    int port = want_port(ctx, args[1], "net_listen");
    return make_int(bind_socket(ctx, host, port, SOCK_STREAM,
                                net_kind::listener, "net_listen"));
}

value n_accept(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_net) {
        throw vm_error("net_accept is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    net_socket listener =
        want_socket(ctx, args[0], net_kind::listener, "net_accept");
    sockaddr_storage peer{};
    socklen_t peer_length = sizeof(peer);
    int fd = -1;
    do {
        fd = ::accept(listener.fd, reinterpret_cast<sockaddr*>(&peer),
                      &peer_length);
    } while (fd < 0 && errno == EINTR);
    if (fd < 0) {
        if (would_block(errno)) {
            // a non blocking listener with nothing queued is a normal empty
            // result, while a blocking one only reaches this after a timeout
            if (socket_nonblocking(listener.fd)) {
                return null_value;
            }
            throw vm_error("net_accept: timed out", ctx.pc);
        }
        fail_errno(ctx, "net_accept", errno);
    }
    mark_cloexec(fd);
    return make_int(register_socket(fd, net_kind::stream));
}

value n_connect(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_net) {
        throw vm_error("net_connect is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    std::string host = want_text(ctx, args[0], "net_connect");
    int port = want_port(ctx, args[1], "net_connect");
    resolved_addresses list =
        resolve(ctx, host, port, SOCK_STREAM, false, "net_connect");

    int last_error = 0;
    for (const addrinfo* ai = list.head; ai != nullptr; ai = ai->ai_next) {
        int fd = ::socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
        if (fd < 0) {
            last_error = errno;
            continue;
        }
        mark_cloexec(fd);
        int rc = 0;
        do {
            rc = ::connect(fd, ai->ai_addr, ai->ai_addrlen);
        } while (rc < 0 && errno == EINTR);
        if (rc == 0) {
            return make_int(register_socket(fd, net_kind::stream));
        }
        last_error = errno;
        ::close(fd);
    }
    if (last_error == 0) {
        last_error = ECONNREFUSED;
    }
    fail_errno(ctx, "net_connect", last_error);
}

value n_read(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_net) {
        throw vm_error("net_read is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    int handle = static_cast<int>(want_int(ctx, args[0], "net_read"));
    net_socket socket = want_socket(ctx, args[0], net_kind::stream, "net_read");
    std::int64_t count = want_int(ctx, args[1], "net_read");
    constexpr std::int64_t limit = 16 * 1024 * 1024;
    if (count <= 0 || count > limit) {
        throw vm_error("net_read expects a byte count between 1 and " +
                           std::to_string(limit),
                       ctx.pc);
    }

    // a line read may have pulled a whole chunk off the wire and kept the
    // bytes after the newline, so hand those back first
    std::string buffered = pending_take(handle, static_cast<std::size_t>(count));
    if (!buffered.empty()) {
        return make_text(ctx, buffered);
    }

    std::vector<char> buffer(static_cast<std::size_t>(count));
    ssize_t got = -1;
    do {
        got = ::recv(socket.fd, buffer.data(), buffer.size(), 0);
    } while (got < 0 && errno == EINTR);
    if (got < 0) {
        if (would_block(errno)) {
            if (socket_nonblocking(socket.fd)) {
                return null_value;
            }
            throw vm_error("net_read: timed out", ctx.pc);
        }
        fail_errno(ctx, "net_read", errno);
    }
    if (got == 0) {
        // eof is not an error and not an empty string, because empty is a
        // valid result for a peer that sent nothing this time around
        return null_value;
    }
    return make_text(ctx, std::string(buffer.data(),
                                      static_cast<std::size_t>(got)));
}

value n_read_line(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_net) {
        throw vm_error("net_read_line is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    int handle = static_cast<int>(want_int(ctx, args[0], "net_read_line"));
    net_socket socket =
        want_socket(ctx, args[0], net_kind::stream, "net_read_line");
    constexpr std::size_t limit = 1024 * 1024;

    std::string line;
    while (true) {
        std::string buffered = pending_take(handle, limit);
        if (!buffered.empty()) {
            const std::size_t at = buffered.find('\n');
            if (at != std::string::npos) {
                line += buffered.substr(0, at);
                pending_prepend(handle, buffered.substr(at + 1));
                break;
            }
            line += buffered;
            if (line.size() >= limit) {
                throw vm_error("net_read_line: line is longer than " +
                                   std::to_string(limit) + " bytes",
                               ctx.pc);
            }
        }

        char chunk[4096];
        ssize_t got = -1;
        do {
            got = ::recv(socket.fd, chunk, sizeof(chunk), 0);
        } while (got < 0 && errno == EINTR);
        if (got < 0) {
            if (would_block(errno)) {
                if (socket_nonblocking(socket.fd)) {
                    // keep the half line for the next attempt instead of
                    // losing bytes the peer already sent
                    pending_prepend(handle, line);
                    return null_value;
                }
                throw vm_error("net_read_line: timed out", ctx.pc);
            }
            fail_errno(ctx, "net_read_line", errno);
        }
        if (got == 0) {
            if (line.empty()) {
                return null_value;
            }
            break;
        }
        pending_add(handle, chunk, static_cast<std::size_t>(got));
    }
    if (!line.empty() && line.back() == '\r') {
        line.pop_back();
    }
    return make_text(ctx, line);
}

value n_write(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_net) {
        throw vm_error("net_write is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    net_socket socket =
        want_socket(ctx, args[0], net_kind::stream, "net_write");
    std::string text = want_text(ctx, args[1], "net_write");

    std::size_t sent = 0;
    while (sent < text.size()) {
        ssize_t n = -1;
        do {
            n = ::send(socket.fd, text.data() + sent, text.size() - sent,
                       MSG_NOSIGNAL);
        } while (n < 0 && errno == EINTR);
        if (n < 0) {
            if (would_block(errno)) {
                if (socket_nonblocking(socket.fd)) {
                    throw vm_error("net_write: would block after " +
                                       std::to_string(sent) + " bytes",
                                   ctx.pc);
                }
                throw vm_error("net_write: timed out after " +
                                   std::to_string(sent) + " bytes",
                               ctx.pc);
            }
            fail_errno(ctx, "net_write", errno);
        }
        if (n == 0) {
            throw vm_error("net_write: connection closed", ctx.pc);
        }
        sent += static_cast<std::size_t>(n);
    }
    return make_int(static_cast<std::int64_t>(sent));
}

value n_close(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_net) {
        throw vm_error("net_close is disabled by sandbox policy", ctx.pc, "security");
    }
    int fd = take_socket(ctx, args[0], "net_close");
    // close after a send timeout can report an error that no caller can act on,
    // and the descriptor is gone either way
    ::close(fd);
    return null_value;
}

value n_set_timeout(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_net) {
        throw vm_error("net_set_timeout is disabled by sandbox policy", ctx.pc, "security");
    }
    net_socket socket = want_any_socket(ctx, args[0], "net_set_timeout");
    std::int64_t ms = want_int(ctx, args[1], "net_set_timeout");
    if (ms < 0) {
        throw vm_error("net_set_timeout expects a non negative number of milliseconds",
                       ctx.pc);
    }
    timeval tv{};
    tv.tv_sec = static_cast<time_t>(ms / 1000);
    tv.tv_usec = static_cast<suseconds_t>((ms % 1000) * 1000);
    if (setsockopt(socket.fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv)) != 0 ||
        setsockopt(socket.fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv)) != 0) {
        fail_errno(ctx, "net_set_timeout", errno);
    }
    return null_value;
}

value n_port(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_net) {
        throw vm_error("net_port is disabled by sandbox policy", ctx.pc, "security");
    }
    net_socket socket = want_any_socket(ctx, args[0], "net_port");
    sockaddr_storage storage{};
    socklen_t length = sizeof(storage);
    if (getsockname(socket.fd, reinterpret_cast<sockaddr*>(&storage),
                    &length) != 0) {
        fail_errno(ctx, "net_port", errno);
    }
    return make_int(address_port(reinterpret_cast<const sockaddr*>(&storage)));
}

value n_local(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_net) {
        throw vm_error("net_local is disabled by sandbox policy", ctx.pc, "security");
    }
    net_socket socket = want_any_socket(ctx, args[0], "net_local");
    return address_of(ctx, socket, false, "net_local");
}

value n_peer(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_net) {
        throw vm_error("net_peer is disabled by sandbox policy", ctx.pc, "security");
    }
    net_socket socket = want_socket(ctx, args[0], net_kind::stream, "net_peer");
    return address_of(ctx, socket, true, "net_peer");
}

// udp

value n_udp(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_net) {
        throw vm_error("net_udp is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    std::string host = want_text(ctx, args[0], "net_udp");
    int port = want_port(ctx, args[1], "net_udp");
    return make_int(bind_socket(ctx, host, port, SOCK_DGRAM,
                                net_kind::datagram, "net_udp"));
}

value n_send_to(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_net) {
        throw vm_error("net_send_to is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    net_socket socket =
        want_socket(ctx, args[0], net_kind::datagram, "net_send_to");
    std::string host = want_text(ctx, args[1], "net_send_to");
    int port = want_port(ctx, args[2], "net_send_to");
    std::string text = want_text(ctx, args[3], "net_send_to");

    resolved_addresses list =
        resolve(ctx, host, port, SOCK_DGRAM, false, "net_send_to");
    int last_error = 0;
    for (const addrinfo* ai = list.head; ai != nullptr; ai = ai->ai_next) {
        ssize_t n = -1;
        do {
            n = ::sendto(socket.fd, text.data(), text.size(), 0, ai->ai_addr,
                         ai->ai_addrlen);
        } while (n < 0 && errno == EINTR);
        if (n >= 0) {
            return make_int(static_cast<std::int64_t>(n));
        }
        last_error = errno;
        if (!would_block(last_error)) {
            break;
        }
    }
    if (would_block(last_error)) {
        if (socket_nonblocking(socket.fd)) {
            throw vm_error("net_send_to: would block", ctx.pc);
        }
        throw vm_error("net_send_to: timed out", ctx.pc);
    }
    if (last_error == 0) {
        last_error = EINVAL;
    }
    fail_errno(ctx, "net_send_to", last_error);
}

value n_recv_from(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_net) {
        throw vm_error("net_recv_from is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    net_socket socket =
        want_socket(ctx, args[0], net_kind::datagram, "net_recv_from");
    std::int64_t count = want_int(ctx, args[1], "net_recv_from");
    constexpr std::int64_t limit = 65535;
    if (count <= 0 || count > limit) {
        throw vm_error("net_recv_from expects a byte count between 1 and " +
                           std::to_string(limit),
                       ctx.pc);
    }

    std::vector<char> buffer(static_cast<std::size_t>(count));
    sockaddr_storage from{};
    socklen_t from_length = sizeof(from);
    ssize_t got = -1;
    do {
        got = ::recvfrom(socket.fd, buffer.data(), buffer.size(), 0,
                         reinterpret_cast<sockaddr*>(&from), &from_length);
    } while (got < 0 && errno == EINTR);
    if (got < 0) {
        if (would_block(errno)) {
            // udp has no eof, so null unambiguously means "no datagram yet"
            if (socket_nonblocking(socket.fd)) {
                return null_value;
            }
            throw vm_error("net_recv_from: timed out", ctx.pc);
        }
        fail_errno(ctx, "net_recv_from", errno);
    }

    const sockaddr* address = reinterpret_cast<const sockaddr*>(&from);
    object_header* list = ctx.h.alloc_list(3);
    value* items = list_data(list);
    items[0] = make_text(ctx, std::string(buffer.data(),
                                          static_cast<std::size_t>(got)));
    items[1] = make_text(ctx, numeric_host(address, from_length));
    items[2] = make_int(address_port(address));
    return make_obj(list);
}

// dns

value n_resolve(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_net) {
        throw vm_error("net_resolve is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    std::string host = want_text(ctx, args[0], "net_resolve");
    if (host.empty()) {
        throw vm_error("net_resolve expects a host name", ctx.pc);
    }
    resolved_addresses list =
        resolve(ctx, host, 0, SOCK_STREAM, false, "net_resolve");

    std::vector<std::string> names;
    std::unordered_set<std::string> seen;
    for (const addrinfo* ai = list.head; ai != nullptr; ai = ai->ai_next) {
        std::string name = numeric_host(ai->ai_addr,
                                        static_cast<socklen_t>(ai->ai_addrlen));
        if (name.empty() || !seen.insert(name).second) {
            continue;
        }
        names.push_back(std::move(name));
    }

    object_header* out = ctx.h.alloc_list(names.size());
    value* items = list_data(out);
    for (std::size_t i = 0; i < names.size(); ++i) {
        items[i] = make_text(ctx, names[i]);
    }
    return make_obj(out);
}

// blocking, polling, and readiness

value n_set_blocking(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_net) {
        throw vm_error("net_set_blocking is disabled by sandbox policy", ctx.pc, "security");
    }
    net_socket socket = want_any_socket(ctx, args[0], "net_set_blocking");
    std::int64_t on = want_int(ctx, args[1], "net_set_blocking");
    int flags = fcntl(socket.fd, F_GETFL, 0);
    if (flags < 0) {
        fail_errno(ctx, "net_set_blocking", errno);
    }
    if (on != 0) {
        flags &= ~O_NONBLOCK;
    } else {
        flags |= O_NONBLOCK;
    }
    if (fcntl(socket.fd, F_SETFL, flags) != 0) {
        fail_errno(ctx, "net_set_blocking", errno);
    }
    return null_value;
}

value n_available(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_net) {
        throw vm_error("net_available is disabled by sandbox policy", ctx.pc, "security");
    }
    int handle = static_cast<int>(want_int(ctx, args[0], "net_available"));
    net_socket socket = want_any_socket(ctx, args[0], "net_available");
    int bytes = 0;
    if (ioctl(socket.fd, FIONREAD, &bytes) != 0) {
        bytes = 0;
    }
    if (bytes < 0) {
        bytes = 0;
    }
    return make_int(static_cast<std::int64_t>(bytes) +
                    static_cast<std::int64_t>(pending_size(handle)));
}

value n_select(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_net) {
        throw vm_error("net_select is disabled by sandbox policy", ctx.pc, "security");
    }
    object_header* readers = want_list(ctx, args[0], "net_select");
    object_header* writers = want_list(ctx, args[1], "net_select");
    std::int64_t timeout = want_int(ctx, args[2], "net_select");
    if (timeout < -1) {
        throw vm_error("net_select expects a timeout of -1 or milliseconds",
                       ctx.pc);
    }

    struct waited {
        int handle;
        bool write;
    };
    std::vector<waited> order;
    std::vector<pollfd> fds;

    auto add = [&](object_header* list, bool write) {
        value* items = list_data(list);
        for (std::uint32_t i = 0; i < list->length; ++i) {
            std::int64_t handle = want_int(ctx, items[i], "net_select");
            if (handle <= 0) {
                throw vm_error("net_select: unknown socket handle", ctx.pc);
            }
            net_socket socket = want_any_socket(ctx, items[i], "net_select");
            pollfd entry{};
            entry.fd = socket.fd;
            entry.events = write ? POLLOUT : POLLIN;
            fds.push_back(entry);
            order.push_back(waited{static_cast<int>(handle), write});
        }
    };
    add(readers, false);
    add(writers, true);

    int ready = 0;
    do {
        ready = ::poll(fds.data(), fds.size(),
                       timeout < 0 ? -1 : static_cast<int>(timeout));
    } while (ready < 0 && errno == EINTR);
    if (ready < 0) {
        fail_errno(ctx, "net_select", errno);
    }

    std::vector<int> can_read;
    std::vector<int> can_write;
    if (ready > 0) {
        for (std::size_t i = 0; i < fds.size(); ++i) {
            const short revents = fds[i].revents;
            if (revents == 0) {
                continue;
            }
            // hangup and error count as ready so a caller cannot park on a
            // dead socket waiting for an event that will never come
            if (order[i].write) {
                if ((revents & (POLLOUT | POLLERR | POLLHUP | POLLNVAL)) != 0) {
                    can_write.push_back(order[i].handle);
                }
            } else if ((revents & (POLLIN | POLLERR | POLLHUP | POLLNVAL)) !=
                       0) {
                can_read.push_back(order[i].handle);
            }
        }
    }

    object_header* out = ctx.h.alloc_list(2);
    value* items = list_data(out);
    items[0] = make_handle_list(ctx, can_read);
    items[1] = make_handle_list(ctx, can_write);
    return make_obj(out);
}

} // namespace

namespace net_detail {

int connect_tcp(native_context& ctx, const std::string& host, int port,
                const char* what) {
    resolved_addresses list = resolve(ctx, host, port, SOCK_STREAM, false, what);
    int last_error = 0;
    for (const addrinfo* ai = list.head; ai != nullptr; ai = ai->ai_next) {
        int fd = ::socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
        if (fd < 0) {
            last_error = errno;
            continue;
        }
        mark_cloexec(fd);
        int rc = 0;
        do {
            rc = ::connect(fd, ai->ai_addr, ai->ai_addrlen);
        } while (rc < 0 && errno == EINTR);
        if (rc == 0) {
            return fd;
        }
        last_error = errno;
        ::close(fd);
    }
    if (last_error == 0) {
        last_error = ECONNREFUSED;
    }
    fail_errno(ctx, what, last_error);
}

void close_fd(int fd) noexcept {
    if (fd >= 0) {
        // the result is not actionable after an error path, and the descriptor
        // is gone either way
        ::close(fd);
    }
}

void set_receive_timeout(int fd, int ms) {
    timeval tv{};
    tv.tv_sec = ms / 1000;
    tv.tv_usec = (ms % 1000) * 1000;
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
}

bool fd_of(int handle, int& fd) {
    if (handle <= 0) {
        return false;
    }
    std::lock_guard<std::mutex> guard(registry_lock());
    auto it = registry().find(handle);
    if (it == registry().end()) {
        return false;
    }
    fd = it->second.fd;
    return true;
}

bool kind_of(int handle, int& kind) {
    if (handle <= 0) {
        return false;
    }
    std::lock_guard<std::mutex> guard(registry_lock());
    auto it = registry().find(handle);
    if (it == registry().end()) {
        return false;
    }
    kind = static_cast<int>(it->second.kind);
    return true;
}

int register_fd(int fd, int kind) {
    switch (kind) {
    case 0:
        return register_socket(fd, net_kind::listener);
    case 1:
        return register_socket(fd, net_kind::stream);
    case 2:
        return register_socket(fd, net_kind::datagram);
    default:
        return register_socket(fd, net_kind::stream);
    }
}

bool close_handle(int handle) {
    if (handle <= 0) {
        return false;
    }
    int fd = -1;
    {
        std::lock_guard<std::mutex> guard(registry_lock());
        auto it = registry().find(handle);
        if (it == registry().end()) {
            return false;
        }
        fd = it->second.fd;
        registry().erase(it);
    }
    ::close(fd);
    return true;
}

} // namespace net_detail

const native_entry net_native_table[] = {
    {"net_listen", 2, n_listen},
    {"net_accept", 1, n_accept},
    {"net_connect", 2, n_connect},
    {"net_read", 2, n_read},
    {"net_read_line", 1, n_read_line},
    {"net_write", 2, n_write},
    {"net_close", 1, n_close},
    {"net_set_timeout", 2, n_set_timeout},
    {"net_port", 1, n_port},
    {"net_local", 1, n_local},
    {"net_peer", 1, n_peer},
    {"net_udp", 2, n_udp},
    {"net_send_to", 4, n_send_to},
    {"net_recv_from", 2, n_recv_from},
    {"net_resolve", 1, n_resolve},
    {"net_set_blocking", 2, n_set_blocking},
    {"net_available", 1, n_available},
    {"net_select", 3, n_select},
};

const std::size_t net_native_count =
    sizeof(net_native_table) / sizeof(net_native_table[0]);

} // namespace virex
