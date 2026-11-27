#include "stdlib/native/net/net_iface_native.h"

#include "stdlib/native/native_util.h"

#include <ifaddrs.h>
#include <net/if.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>

#ifdef __linux__
#include <netpacket/packet.h>
#endif

#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace virex {

namespace {

using native::list;
using native::text;
using native::want_int;
using native::want_text;

struct interface_entry {
    std::string name;
    unsigned flags = 0;
    int mtu = 0;
    std::string mac;
    std::vector<std::pair<std::string, std::string>> addresses;
};

interface_entry* find_entry(std::vector<interface_entry>& entries,
                            const std::string& name) {
    for (interface_entry& entry : entries) {
        if (entry.name == name) {
            return &entry;
        }
    }
    return nullptr;
}

std::string numeric_host(const sockaddr* address, socklen_t length) {
    char host[NI_MAXHOST];
    if (getnameinfo(address, length, host, sizeof(host), nullptr, 0,
                    NI_NUMERICHOST) != 0) {
        return std::string();
    }
    return std::string(host);
}

std::string format_mac(const unsigned char* bytes, unsigned count) {
    static const char digits[] = "0123456789abcdef";
    std::string out;
    out.reserve(count * 3);
    for (unsigned i = 0; i < count; ++i) {
        if (i != 0) {
            out.push_back(':');
        }
        out.push_back(digits[bytes[i] >> 4]);
        out.push_back(digits[bytes[i] & 0x0fu]);
    }
    return out;
}

void read_mtu(interface_entry& entry, int socket_fd) {
    struct ifreq request {};
    if (entry.name.size() >= IFNAMSIZ) {
        return;
    }
    std::snprintf(request.ifr_name, IFNAMSIZ, "%s", entry.name.c_str());
    if (::ioctl(socket_fd, SIOCGIFMTU, &request) == 0) {
        entry.mtu = request.ifr_mtu;
    }
}

value interface_map(native_context& ctx, const interface_entry& entry) {
    object_header* out = ctx.h.alloc_map();
    native::set_text(ctx, out, "name", text(ctx, entry.name));
    native::set_text(ctx, out, "up",
                     make_int((entry.flags & IFF_UP) != 0 ? 1 : 0));
    native::set_text(ctx, out, "loopback",
                     make_int((entry.flags & IFF_LOOPBACK) != 0 ? 1 : 0));
    native::set_text(ctx, out, "running",
                     make_int((entry.flags & IFF_RUNNING) != 0 ? 1 : 0));
    native::set_text(ctx, out, "mtu", make_int(entry.mtu));
    native::set_text(ctx, out, "mac", text(ctx, entry.mac));

    std::vector<value> addresses;
    addresses.reserve(entry.addresses.size());
    for (const auto& pair : entry.addresses) {
        object_header* one = ctx.h.alloc_map();
        native::set_text(ctx, one, "address", text(ctx, pair.first));
        native::set_text(ctx, one, "family", text(ctx, pair.second));
        addresses.push_back(make_obj(one));
    }
    native::set_text(ctx, out, "addresses", list(ctx, addresses));
    return make_obj(out);
}

value n_interfaces(native_context& ctx, const value*, std::size_t) {
    if (!ctx.allow_net) {
        throw vm_error("net_interfaces is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    struct ifaddrs* head = nullptr;
    if (::getifaddrs(&head) != 0) {
        native::fail_errno(ctx, "net_interfaces", errno);
    }

    std::vector<interface_entry> entries;
    for (const struct ifaddrs* it = head; it != nullptr; it = it->ifa_next) {
        if (it->ifa_name == nullptr) {
            continue;
        }
        const std::string name = it->ifa_name;
        interface_entry* entry = find_entry(entries, name);
        if (entry == nullptr) {
            entries.push_back(interface_entry{});
            entry = &entries.back();
            entry->name = name;
        }
        entry->flags |= it->ifa_flags;

        if (it->ifa_addr == nullptr) {
            continue;
        }
        const int family = it->ifa_addr->sa_family;
        if (family == AF_INET) {
            const socklen_t length = sizeof(sockaddr_in);
            entry->addresses.emplace_back(
                numeric_host(it->ifa_addr, length), "inet");
        } else if (family == AF_INET6) {
            const socklen_t length = sizeof(sockaddr_in6);
            entry->addresses.emplace_back(
                numeric_host(it->ifa_addr, length), "inet6");
#ifdef __linux__
        } else if (family == AF_PACKET) {
            const auto* link =
                reinterpret_cast<const sockaddr_ll*>(it->ifa_addr);
            if (entry->mac.empty() && link->sll_halen != 0) {
                entry->mac =
                    format_mac(link->sll_addr, link->sll_halen);
            }
#endif
        }
    }
    ::freeifaddrs(head);

    const int probe = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (probe >= 0) {
        for (interface_entry& entry : entries) {
            read_mtu(entry, probe);
        }
        ::close(probe);
    }

    std::sort(entries.begin(), entries.end(),
              [](const interface_entry& a, const interface_entry& b) {
                  return a.name < b.name;
              });

    std::vector<value> out;
    out.reserve(entries.size());
    for (const interface_entry& entry : entries) {
        out.push_back(interface_map(ctx, entry));
    }
    return list(ctx, out);
}

std::string proto_of(native_context& ctx, const value* args, std::size_t argc,
                     const char* what) {
    if (argc < 2) {
        return "tcp";
    }
    const std::string proto = want_text(ctx, args[1], what);
    if (proto != "tcp" && proto != "udp") {
        throw vm_error(std::string(what) + " expects \"tcp\" or \"udp\"", ctx.pc);
    }
    return proto;
}

value n_service_port(native_context& ctx, const value* args, std::size_t argc) {
    if (!ctx.allow_net) {
        throw vm_error("net_service_port is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    const std::string name = want_text(ctx, args[0], "net_service_port");
    const std::string proto = proto_of(ctx, args, argc, "net_service_port");
    const struct servent* entry =
        ::getservbyname(name.c_str(), proto.c_str());
    if (entry == nullptr) {
        return null_value;
    }
    return make_int(ntohs(static_cast<std::uint16_t>(entry->s_port)));
}

value n_service_name(native_context& ctx, const value* args, std::size_t argc) {
    if (!ctx.allow_net) {
        throw vm_error("net_service_name is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    const std::int64_t port = want_int(ctx, args[0], "net_service_name");
    if (port < 0 || port > 65535) {
        throw vm_error("net_service_name expects a port between 0 and 65535",
                       ctx.pc);
    }
    const std::string proto = proto_of(ctx, args, argc, "net_service_name");
    const struct servent* entry = ::getservbyport(
        htons(static_cast<std::uint16_t>(port)), proto.c_str());
    if (entry == nullptr) {
        return null_value;
    }
    return text(ctx, entry->s_name);
}

} // namespace

const native_entry net_iface_native_table[] = {
    {"net_interfaces", 0, n_interfaces},
    {"net_service_port", 1, n_service_port, 1, 2},
    {"net_service_name", 1, n_service_name, 1, 2},
};

const std::size_t net_iface_native_count =
    sizeof(net_iface_native_table) / sizeof(net_iface_native_table[0]);

} // namespace virex
