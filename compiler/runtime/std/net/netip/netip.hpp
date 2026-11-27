#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <string>
#include <tuple>
#include <utility>

namespace gocpp {

struct NetipAddr {
    // addr holds IPv4 in first 4 bytes when is4; IPv6 in 16 bytes when !is4.
    std::array<std::uint8_t, 16> addr{};
    std::string zone;
    bool is4 = false;
    bool is6 = false; // true for IPv6 (including v4-mapped represented as IPv6)
    bool valid = false;

    bool operator==(const NetipAddr& o) const {
        if (valid != o.valid) return false;
        if (!valid) return true;
        if (is4 != o.is4 || is6 != o.is6) return false;
        if (is4) {
            return std::memcmp(addr.data(), o.addr.data(), 4) == 0 && zone == o.zone;
        }
        return addr == o.addr && zone == o.zone;
    }
    bool operator!=(const NetipAddr& o) const { return !(*this == o); }
};

inline NetipAddr netip_addr_invalid() { return NetipAddr{}; }

inline NetipAddr netip_addr_from4(std::array<std::uint8_t, 4> a4) {
    NetipAddr ip;
    ip.valid = true;
    ip.is4 = true;
    ip.is6 = false;
    for (int i = 0; i < 4; ++i) ip.addr[static_cast<std::size_t>(i)] = a4[static_cast<std::size_t>(i)];
    return ip;
}

inline NetipAddr netip_addr_from16(std::array<std::uint8_t, 16> a16) {
    NetipAddr ip;
    ip.valid = true;
    ip.is4 = false;
    ip.is6 = true;
    ip.addr = a16;
    return ip;
}

inline std::tuple<NetipAddr, bool> netip_addr_from_slice(const Slice<std::uint8_t>& b) {
    if (b.len == 4) {
        std::array<std::uint8_t, 4> a{};
        for (std::size_t i = 0; i < 4; ++i) a[i] = b[i];
        return std::make_tuple(netip_addr_from4(a), true);
    }
    if (b.len == 16) {
        std::array<std::uint8_t, 16> a{};
        for (std::size_t i = 0; i < 16; ++i) a[i] = b[i];
        return std::make_tuple(netip_addr_from16(a), true);
    }
    return std::make_tuple(NetipAddr{}, false);
}

inline bool netip_addr_is_valid(const NetipAddr& ip) { return ip.valid; }
inline bool netip_addr_is4(const NetipAddr& ip) { return ip.valid && ip.is4; }
inline bool netip_addr_is6(const NetipAddr& ip) { return ip.valid && ip.is6; }

inline bool netip_addr_is4_in6(const NetipAddr& ip) {
    if (!ip.valid || !ip.is6) return false;
    // ::ffff:0:0/96
    for (int i = 0; i < 10; ++i) if (ip.addr[static_cast<std::size_t>(i)] != 0) return false;
    return ip.addr[10] == 0xff && ip.addr[11] == 0xff;
}

inline bool netip_addr_is_unspecified(const NetipAddr& ip) {
    if (!ip.valid) return false;
    if (ip.is4) {
        return ip.addr[0] == 0 && ip.addr[1] == 0 && ip.addr[2] == 0 && ip.addr[3] == 0;
    }
    for (int i = 0; i < 16; ++i) if (ip.addr[static_cast<std::size_t>(i)] != 0) return false;
    return ip.zone.empty();
}

inline bool netip_addr_is_loopback(const NetipAddr& ip) {
    if (!ip.valid) return false;
    if (ip.is4) {
        return ip.addr[0] == 127;
    }
    if (netip_addr_is4_in6(ip)) {
        return ip.addr[12] == 127;
    }
    bool all_zero = true;
    for (int i = 0; i < 15; ++i) if (ip.addr[static_cast<std::size_t>(i)] != 0) { all_zero = false; break; }
    return all_zero && ip.addr[15] == 1;
}

inline bool netip_addr_is_multicast(const NetipAddr& ip) {
    if (!ip.valid) return false;
    if (ip.is4) return (ip.addr[0] & 0xf0) == 0xe0;
    return ip.addr[0] == 0xff;
}

inline bool netip_addr_is_link_local_unicast(const NetipAddr& ip) {
    if (!ip.valid) return false;
    if (ip.is4) return ip.addr[0] == 169 && ip.addr[1] == 254;
    if (netip_addr_is4_in6(ip)) return ip.addr[12] == 169 && ip.addr[13] == 254;
    return ip.addr[0] == 0xfe && (ip.addr[1] & 0xc0) == 0x80;
}

inline bool netip_addr_is_link_local_multicast(const NetipAddr& ip) {
    if (!ip.valid) return false;
    if (ip.is4) return ip.addr[0] == 224 && ip.addr[1] == 0 && ip.addr[2] == 0;
    if (netip_addr_is4_in6(ip)) return ip.addr[12] == 224 && ip.addr[13] == 0 && ip.addr[14] == 0;
    return ip.addr[0] == 0xff && (ip.addr[1] & 0x0f) == 0x02;
}

inline bool netip_addr_is_interface_local_multicast(const NetipAddr& ip) {
    if (!ip.valid || ip.is4) return false;
    return ip.addr[0] == 0xff && (ip.addr[1] & 0x0f) == 0x01;
}

inline bool netip_addr_is_private(const NetipAddr& ip) {
    if (!ip.valid) return false;
    if (ip.is4) {
        if (ip.addr[0] == 10) return true;
        if (ip.addr[0] == 172 && (ip.addr[1] & 0xf0) == 0x10) return true;
        if (ip.addr[0] == 192 && ip.addr[1] == 168) return true;
        return false;
    }
    // fc00::/7
    return (ip.addr[0] & 0xfe) == 0xfc;
}

inline int netip_addr_bit_len(const NetipAddr& ip) {
    if (!ip.valid) return 0;
    return ip.is4 ? 32 : 128;
}

inline std::array<std::uint8_t, 4> netip_addr_as4(const NetipAddr& ip) {
    if (!ip.valid || !ip.is4) {
        panic(std::string("netip: As4 called on non-IPv4 address"));
    }
    std::array<std::uint8_t, 4> out{};
    for (int i = 0; i < 4; ++i) out[static_cast<std::size_t>(i)] = ip.addr[static_cast<std::size_t>(i)];
    return out;
}

inline std::array<std::uint8_t, 16> netip_addr_as16(const NetipAddr& ip) {
    std::array<std::uint8_t, 16> out{};
    if (!ip.valid) return out;
    if (ip.is4) {
        // v4-mapped v6
        out[10] = 0xff; out[11] = 0xff;
        out[12] = ip.addr[0]; out[13] = ip.addr[1]; out[14] = ip.addr[2]; out[15] = ip.addr[3];
        return out;
    }
    out = ip.addr;
    return out;
}

inline Slice<std::uint8_t> netip_addr_as_slice(const NetipAddr& ip) {
    if (!ip.valid) return Slice<std::uint8_t>(nullptr);
    if (ip.is4) {
        auto buf = std::make_shared<std::vector<std::uint8_t>>(4);
        for (int i = 0; i < 4; ++i) (*buf)[static_cast<std::size_t>(i)] = ip.addr[static_cast<std::size_t>(i)];
        return Slice<std::uint8_t>(buf, 0, 4, 4);
    }
    auto buf = std::make_shared<std::vector<std::uint8_t>>(16);
    for (int i = 0; i < 16; ++i) (*buf)[static_cast<std::size_t>(i)] = ip.addr[static_cast<std::size_t>(i)];
    return Slice<std::uint8_t>(buf, 0, 16, 16);
}

inline std::string netip_addr_string(const NetipAddr& ip) {
    if (!ip.valid) return "invalid IP";
    if (ip.is4) {
        return std::to_string(ip.addr[0]) + "." + std::to_string(ip.addr[1]) + "." +
               std::to_string(ip.addr[2]) + "." + std::to_string(ip.addr[3]);
    }
    // IPv4-mapped IPv6
    if (netip_addr_is4_in6(ip)) {
        std::string s = "::ffff:";
        s += std::to_string(ip.addr[12]) + "." + std::to_string(ip.addr[13]) + "." +
             std::to_string(ip.addr[14]) + "." + std::to_string(ip.addr[15]);
        if (!ip.zone.empty()) s += "%" + ip.zone;
        return s;
    }
    // basic IPv6 formatting with :: compression (simple)
    // build 8 hextets
    std::array<std::uint16_t, 8> parts{};
    for (int i = 0; i < 8; ++i) {
        parts[static_cast<std::size_t>(i)] = static_cast<std::uint16_t>(
            (static_cast<std::uint16_t>(ip.addr[static_cast<std::size_t>(2*i)]) << 8) |
             static_cast<std::uint16_t>(ip.addr[static_cast<std::size_t>(2*i+1)]));
    }
    // find longest run of zeros
    int bestStart = -1, bestLen = 0;
    int i = 0;
    while (i < 8) {
        if (parts[static_cast<std::size_t>(i)] == 0) {
            int j = i;
            while (j < 8 && parts[static_cast<std::size_t>(j)] == 0) ++j;
            if (j - i > bestLen) { bestLen = j - i; bestStart = i; }
            i = j;
        } else {
            ++i;
        }
    }
    if (bestLen < 2) { bestStart = -1; bestLen = 0; }
    auto hex4 = [](std::uint16_t v) -> std::string {
        const char* d = "0123456789abcdef";
        std::string s;
        if (v >= 0x1000) s += d[(v >> 12) & 0xf];
        if (v >= 0x100) s += d[(v >> 8) & 0xf];
        if (v >= 0x10) s += d[(v >> 4) & 0xf];
        s += d[v & 0xf];
        return s;
    };
    std::string out;
    i = 0;
    while (i < 8) {
        if (i == bestStart) {
            out += "::";
            i += bestLen;
            if (i >= 8) break;
            continue;
        }
        if (!out.empty() && out.back() != ':') out += ":";
        out += hex4(parts[static_cast<std::size_t>(i)]);
        ++i;
    }
    if (out.empty()) out = "::";
    if (!ip.zone.empty()) out += "%" + ip.zone;
    return out;
}


inline NetipAddr netip_ipv6_link_local_all_nodes() {
    // ff02::1
    std::array<std::uint8_t,16> a{};
    a[0]=0xff; a[1]=0x02; a[15]=1;
    return netip_addr_from16(a);
}
inline NetipAddr netip_ipv6_link_local_all_routers() {
    // ff02::2
    std::array<std::uint8_t,16> a{};
    a[0]=0xff; a[1]=0x02; a[15]=2;
    return netip_addr_from16(a);
}

inline bool netip_addr_is_global_unicast(const NetipAddr& ip) {
    if (!ip.valid) return false;
    // zero addr already invalid
    if (ip.is4) {
        // per Go: false for unspecified and multicast? 0.0.0.0 is unspecified handled separately? IsUnspecified returns true for 0.0.0.0 (valid). Global unicast: not unspecified, not loopback in some defs? Actually Go's IsGlobalUnicast returns true for most addresses including private and IPv4; it returns false for unspecified, loopback, link-local unicast, link-local multicast, interface-local multicast, and other multicast? Need to be careful.
        // But easier: follow common cases. Go: returns true for IPv4 global unicast addresses, and also for private (10/8 etc are considered global unicast by this method? "It also returns true even if ip is in the IPv4 private address space..."). Returns false for 0.0.0.0, 255.255.255.255? 255.255.255.255 is limited broadcast, IsGlobalUnicast false. Multicast false. Loopback 127/8 false.
        if (netip_addr_is_unspecified(ip)) return false;
        if (netip_addr_is_loopback(ip)) return false;
        if (netip_addr_is_multicast(ip)) return false;
        if (netip_addr_is_link_local_unicast(ip)) return false;
        // 255.255.255.255 limited broadcast
        if (ip.addr[0]==255 && ip.addr[1]==255 && ip.addr[2]==255 && ip.addr[3]==255) return false;
        return true;
    }
    // IPv6
    if (netip_addr_is_unspecified(ip)) return false;
    if (netip_addr_is_loopback(ip)) return false;
    if (netip_addr_is_multicast(ip)) return false;
    if (netip_addr_is_link_local_unicast(ip)) return false;
    // IPv4-mapped IPv6 addresses: treat as IPv6 address per BitLen/Is6, but classification follows mapped addr? Go: Is4In6 true means Is6 true; IsGlobalUnicast on ::ffff:8.8.8.8?
    if (netip_addr_is4_in6(ip)) {
        NetipAddr v4 = netip_addr_from4({ip.addr[12],ip.addr[13],ip.addr[14],ip.addr[15]});
        return netip_addr_is_global_unicast(v4);
    }
    return true;
}

inline void write_value(std::ostream& out, const NetipAddr& ip) {
    out << netip_addr_string(ip);
}

// very basic IPv4/IPv6 parsing (not full RFC, but handles common forms and zones)
inline std::tuple<NetipAddr, Error> netip_parse_addr(const std::string& s) {
    if (s.empty()) return std::make_tuple(NetipAddr{}, new_error("ParseAddr(\"" + s + "\"): unable to parse IP"));
    std::string addr = s;
    std::string zone;
    // zone only for IPv6 with %
    std::size_t pct = s.rfind('%');
    if (pct != std::string::npos) {
        zone = s.substr(pct + 1);
        addr = s.substr(0, pct);
        if (zone.empty()) return std::make_tuple(NetipAddr{}, new_error("ParseAddr(\"" + s + "\"): unable to parse IP"));
    }
    // try IPv4 dotted
    bool maybe_v4 = (addr.find('.') != std::string::npos) && (addr.find(':') == std::string::npos);
    if (maybe_v4) {
        if (!zone.empty()) return std::make_tuple(NetipAddr{}, new_error("ParseAddr(\"" + s + "\"): unable to parse IP"));
        std::array<int, 4> parts{};
        int pi = 0;
        std::size_t i = 0;
        while (pi < 4) {
            if (i >= addr.size()) return std::make_tuple(NetipAddr{}, new_error("ParseAddr(\"" + s + "\"): unable to parse IP"));
            // parse decimal
            if (addr[i] < '0' || addr[i] > '9') return std::make_tuple(NetipAddr{}, new_error("ParseAddr(\"" + s + "\"): unable to parse IP"));
            int val = 0;
            std::size_t start = i;
            while (i < addr.size() && addr[i] >= '0' && addr[i] <= '9') {
                val = val * 10 + (addr[i] - '0');
                if (val > 255) return std::make_tuple(NetipAddr{}, new_error("ParseAddr(\"" + s + "\"): unable to parse IP"));
                ++i;
                if (i - start > 3) return std::make_tuple(NetipAddr{}, new_error("ParseAddr(\"" + s + "\"): unable to parse IP"));
            }
            // reject leading zeros like Go? Go's ParseAddr rejects leading zeros in decimal in some cases; but common cases have none. keep simple.
            if (i - start > 1 && addr[start] == '0') return std::make_tuple(NetipAddr{}, new_error("ParseAddr(\"" + s + "\"): unable to parse IP"));
            parts[static_cast<std::size_t>(pi)] = val;
            ++pi;
            if (pi < 4) {
                if (i >= addr.size() || addr[i] != '.') return std::make_tuple(NetipAddr{}, new_error("ParseAddr(\"" + s + "\"): unable to parse IP"));
                ++i;
            }
        }
        if (i != addr.size()) return std::make_tuple(NetipAddr{}, new_error("ParseAddr(\"" + s + "\"): unable to parse IP"));
        std::array<std::uint8_t, 4> a4{};
        for (int k = 0; k < 4; ++k) a4[static_cast<std::size_t>(k)] = static_cast<std::uint8_t>(parts[static_cast<std::size_t>(k)]);
        return std::make_tuple(netip_addr_from4(a4), Error{});
    }
    // IPv6 (including embedded v4) - basic parser
    // handle ::
    std::array<std::uint16_t, 8> parts6{};
    int n = 0;
    int elision = -1;
    std::size_t i = 0;
    if (addr.size() >= 2 && addr[0] == ':' && addr[1] == ':') {
        elision = 0;
        i = 2;
        if (i == addr.size()) {
            NetipAddr ip = netip_addr_from16({});
            ip.zone = zone;
            return std::make_tuple(ip, Error{});
        }
    } else if (!addr.empty() && addr[0] == ':') {
        return std::make_tuple(NetipAddr{}, new_error("ParseAddr(\"" + s + "\"): unable to parse IP"));
    }
    while (i < addr.size()) {
        if (n == 8) return std::make_tuple(NetipAddr{}, new_error("ParseAddr(\"" + s + "\"): unable to parse IP"));
        // read hex until : or . or end
        std::size_t j = i;
        while (j < addr.size() && addr[j] != ':' && addr[j] != '.') ++j;
        if (j < addr.size() && addr[j] == '.') {
            // embedded IPv4 must be last 2 hextets
            if (n > 6) return std::make_tuple(NetipAddr{}, new_error("ParseAddr(\"" + s + "\"): unable to parse IP"));
            // parse dotted quad from i
            std::array<int, 4> v4{};
            int pi = 0;
            std::size_t k = i;
            while (pi < 4) {
                if (k >= addr.size()) return std::make_tuple(NetipAddr{}, new_error("ParseAddr(\"" + s + "\"): unable to parse IP"));
                if (addr[k] < '0' || addr[k] > '9') return std::make_tuple(NetipAddr{}, new_error("ParseAddr(\"" + s + "\"): unable to parse IP"));
                int val = 0; std::size_t st = k;
                while (k < addr.size() && addr[k] >= '0' && addr[k] <= '9') { val = val*10 + (addr[k]-'0'); if (val>255) return std::make_tuple(NetipAddr{}, new_error("ParseAddr(\"" + s + "\"): unable to parse IP")); ++k; if (k-st>3) return std::make_tuple(NetipAddr{}, new_error("ParseAddr(\"" + s + "\"): unable to parse IP")); }
                if (k-st>1 && addr[st]=='0') return std::make_tuple(NetipAddr{}, new_error("ParseAddr(\"" + s + "\"): unable to parse IP"));
                v4[static_cast<std::size_t>(pi)] = val; ++pi;
                if (pi < 4) { if (k >= addr.size() || addr[k] != '.') return std::make_tuple(NetipAddr{}, new_error("ParseAddr(\"" + s + "\"): unable to parse IP")); ++k; }
            }
            if (k != addr.size()) return std::make_tuple(NetipAddr{}, new_error("ParseAddr(\"" + s + "\"): unable to parse IP"));
            parts6[static_cast<std::size_t>(n++)] = static_cast<std::uint16_t>((v4[0] << 8) | v4[1]);
            parts6[static_cast<std::size_t>(n++)] = static_cast<std::uint16_t>((v4[2] << 8) | v4[3]);
            i = k;
            break;
        }
        if (j == i) return std::make_tuple(NetipAddr{}, new_error("ParseAddr(\"" + s + "\"): unable to parse IP"));
        if (j - i > 4) return std::make_tuple(NetipAddr{}, new_error("ParseAddr(\"" + s + "\"): unable to parse IP"));
        std::uint32_t val = 0;
        for (std::size_t k = i; k < j; ++k) {
            char c = addr[k]; int d;
            if (c >= '0' && c <= '9') d = c - '0';
            else if (c >= 'a' && c <= 'f') d = 10 + c - 'a';
            else if (c >= 'A' && c <= 'F') d = 10 + c - 'A';
            else return std::make_tuple(NetipAddr{}, new_error("ParseAddr(\"" + s + "\"): unable to parse IP"));
            val = (val << 4) | static_cast<std::uint32_t>(d);
        }
        parts6[static_cast<std::size_t>(n++)] = static_cast<std::uint16_t>(val);
        i = j;
        if (i == addr.size()) break;
        if (addr[i] != ':') return std::make_tuple(NetipAddr{}, new_error("ParseAddr(\"" + s + "\"): unable to parse IP"));
        ++i;
        if (i == addr.size()) return std::make_tuple(NetipAddr{}, new_error("ParseAddr(\"" + s + "\"): unable to parse IP"));
        if (addr[i] == ':') {
            if (elision >= 0) return std::make_tuple(NetipAddr{}, new_error("ParseAddr(\"" + s + "\"): unable to parse IP"));
            elision = n;
            ++i;
            if (i == addr.size()) break;
        }
    }
    if (elision >= 0) {
        int zeros = 8 - n;
        if (zeros < 0) return std::make_tuple(NetipAddr{}, new_error("ParseAddr(\"" + s + "\"): unable to parse IP"));
        // shift tail
        for (int k = n - 1; k >= elision; --k) {
            parts6[static_cast<std::size_t>(k + zeros)] = parts6[static_cast<std::size_t>(k)];
        }
        for (int k = 0; k < zeros; ++k) parts6[static_cast<std::size_t>(elision + k)] = 0;
        n = 8;
    }
    if (n != 8) return std::make_tuple(NetipAddr{}, new_error("ParseAddr(\"" + s + "\"): unable to parse IP"));
    std::array<std::uint8_t, 16> a16{};
    for (int k = 0; k < 8; ++k) {
        a16[static_cast<std::size_t>(2*k)] = static_cast<std::uint8_t>(parts6[static_cast<std::size_t>(k)] >> 8);
        a16[static_cast<std::size_t>(2*k+1)] = static_cast<std::uint8_t>(parts6[static_cast<std::size_t>(k)] & 0xff);
    }
    NetipAddr ip = netip_addr_from16(a16);
    ip.zone = zone;
    return std::make_tuple(ip, Error{});
}

inline NetipAddr netip_must_parse_addr(const std::string& s) {
    auto [ip, err] = netip_parse_addr(s);
    if (!err.is_nil()) panic(err.msg);
    return ip;
}

inline NetipAddr netip_ipv4_unspecified() { return netip_addr_from4({0,0,0,0}); }
inline NetipAddr netip_ipv6_unspecified() { NetipAddr ip = netip_addr_from16({}); return ip; }
inline NetipAddr netip_ipv6_loopback() { std::array<std::uint8_t,16> a{}; a[15]=1; return netip_addr_from16(a); }

inline int netip_addr_compare(const NetipAddr& a, const NetipAddr& b) {
    // zero invalid sorts before valid? go: Less reports by length then address; Compare returns -1/0/1
    if (a == b) return 0;
    // define ordering: invalid < valid; by bitlen then by bytes (v4 vs v6: 32 < 128) then by zone
    auto rank = [](const NetipAddr& ip) -> int { if (!ip.valid) return 0; return ip.is4 ? 1 : 2; };
    int ra = rank(a), rb = rank(b);
    if (ra != rb) return ra < rb ? -1 : 1;
    if (a.is4) {
        int c = std::memcmp(a.addr.data(), b.addr.data(), 4);
        if (c != 0) return c < 0 ? -1 : 1;
        if (a.zone < b.zone) return -1;
        if (a.zone > b.zone) return 1;
        return 0;
    }
    int c = std::memcmp(a.addr.data(), b.addr.data(), 16);
    if (c != 0) return c < 0 ? -1 : 1;
    // ipv6 with zone sorts just after same address without zone in Go's Less
    if (a.zone == b.zone) return 0;
    if (a.zone.empty()) return -1;
    if (b.zone.empty()) return 1;
    if (a.zone < b.zone) return -1;
    return 1;
}

inline bool netip_addr_less(const NetipAddr& a, const NetipAddr& b) {
    return netip_addr_compare(a,b) < 0;
}

inline NetipAddr netip_addr_unmap(const NetipAddr& ip) {
    if (ip.valid && ip.is6 && netip_addr_is4_in6(ip)) {
        std::array<std::uint8_t,4> a4{ip.addr[12], ip.addr[13], ip.addr[14], ip.addr[15]};
        NetipAddr out = netip_addr_from4(a4);
        out.zone = ip.zone; // usually none, but keep
        return out;
    }
    return ip;
}

inline std::string netip_addr_zone(const NetipAddr& ip) {
    if (!ip.valid || ip.is4) return std::string();
    return ip.zone;
}

inline NetipAddr netip_addr_with_zone(const NetipAddr& ip, const std::string& zone) {
    if (!ip.valid || ip.is4) return ip;
    NetipAddr out = ip;
    out.zone = zone;
    return out;
}

// AddrPort
struct NetipAddrPort {
    NetipAddr addr;
    std::uint16_t port = 0;
    bool operator==(const NetipAddrPort& o) const { return addr == o.addr && port == o.port; }
    bool operator!=(const NetipAddrPort& o) const { return !(*this == o); }
};

inline NetipAddrPort netip_addrport_from(const NetipAddr& ip, std::uint16_t port) {
    return NetipAddrPort{ip, port};
}
inline NetipAddr netip_addrport_addr(const NetipAddrPort& p) { return p.addr; }
inline std::uint16_t netip_addrport_port(const NetipAddrPort& p) { return p.port; }
inline bool netip_addrport_is_valid(const NetipAddrPort& p) { return netip_addr_is_valid(p.addr); }

inline std::string netip_addrport_string(const NetipAddrPort& p) {
    if (!netip_addr_is_valid(p.addr)) return "invalid AddrPort";
    std::string as = netip_addr_string(p.addr);
    if (p.addr.is6) {
        return "[" + as + "]:" + std::to_string(p.port);
    }
    return as + ":" + std::to_string(p.port);
}

inline void write_value(std::ostream& out, const NetipAddrPort& p) {
    out << netip_addrport_string(p);
}

inline std::tuple<NetipAddrPort, Error> netip_parse_addrport(const std::string& s) {
    if (s.empty()) return std::make_tuple(NetipAddrPort{}, new_error("invalid AddrPort"));
    // IPv6 form [addr]:port
    if (!s.empty() && s[0] == '[') {
        std::size_t rb = s.find(']');
        if (rb == std::string::npos || rb + 1 >= s.size() || s[rb+1] != ':') {
            return std::make_tuple(NetipAddrPort{}, new_error("invalid AddrPort"));
        }
        std::string as = s.substr(1, rb - 1);
        std::string ps = s.substr(rb + 2);
        if (ps.empty()) return std::make_tuple(NetipAddrPort{}, new_error("invalid AddrPort"));
        auto [ip, err] = netip_parse_addr(as);
        if (!err.is_nil()) return std::make_tuple(NetipAddrPort{}, new_error("invalid AddrPort"));
        // parse port
        std::uint32_t port = 0;
        for (char c : ps) { if (c < '0' || c > '9') return std::make_tuple(NetipAddrPort{}, new_error("invalid AddrPort")); port = port*10 + static_cast<std::uint32_t>(c-'0'); if (port > 65535) return std::make_tuple(NetipAddrPort{}, new_error("invalid AddrPort")); }
        if (ps.size() > 1 && ps[0] == '0') return std::make_tuple(NetipAddrPort{}, new_error("invalid AddrPort"));
        return std::make_tuple(netip_addrport_from(ip, static_cast<std::uint16_t>(port)), Error{});
    }
    // IPv4 form addr:port (last colon)
    std::size_t c = s.rfind(':');
    if (c == std::string::npos) return std::make_tuple(NetipAddrPort{}, new_error("invalid AddrPort"));
    std::string as = s.substr(0, c);
    std::string ps = s.substr(c + 1);
    if (as.find(':') != std::string::npos) return std::make_tuple(NetipAddrPort{}, new_error("invalid AddrPort"));
    if (ps.empty()) return std::make_tuple(NetipAddrPort{}, new_error("invalid AddrPort"));
    auto [ip, err] = netip_parse_addr(as);
    if (!err.is_nil()) return std::make_tuple(NetipAddrPort{}, new_error("invalid AddrPort"));
    std::uint32_t port = 0;
    for (char ch : ps) { if (ch < '0' || ch > '9') return std::make_tuple(NetipAddrPort{}, new_error("invalid AddrPort")); port = port*10 + static_cast<std::uint32_t>(ch-'0'); if (port > 65535) return std::make_tuple(NetipAddrPort{}, new_error("invalid AddrPort")); }
    if (ps.size() > 1 && ps[0] == '0') return std::make_tuple(NetipAddrPort{}, new_error("invalid AddrPort"));
    return std::make_tuple(netip_addrport_from(ip, static_cast<std::uint16_t>(port)), Error{});
}

inline NetipAddrPort netip_must_parse_addrport(const std::string& s) {
    auto [p, err] = netip_parse_addrport(s);
    if (!err.is_nil()) panic(err.msg);
    return p;
}


// Prefix
struct NetipPrefix {
    NetipAddr addr{};
    int bits = -1;

    bool operator==(const NetipPrefix& o) const {
        if (bits != o.bits) return false;
        if (!netip_prefix_is_valid_static(*this) && !netip_prefix_is_valid_static(o)) return true;
        return addr == o.addr;
    }
    bool operator!=(const NetipPrefix& o) const { return !(*this == o); }

    static bool netip_prefix_is_valid_static(const NetipPrefix& p) {
        if (!p.addr.valid) return false;
        if (p.bits < 0) return false;
        int bl = p.addr.is4 ? 32 : 128;
        return p.bits <= bl;
    }
};

inline bool netip_prefix_is_valid(const NetipPrefix& p) {
    return NetipPrefix::netip_prefix_is_valid_static(p);
}

inline NetipPrefix netip_prefix_invalid() {
    NetipPrefix p;
    p.addr = NetipAddr{};
    p.bits = -1;
    return p;
}

inline NetipPrefix netip_prefix_from(const NetipAddr& ip, std::int64_t bits64) {
    NetipPrefix p;
    if (!netip_addr_is_valid(ip)) return netip_prefix_invalid();
    int bl = netip_addr_bit_len(ip);
    if (bits64 < 0 || bits64 > bl) return netip_prefix_invalid();
    p.addr = ip;
    p.bits = static_cast<int>(bits64);
    return p;
}

inline NetipAddr netip_prefix_addr(const NetipPrefix& p) { return p.addr; }
inline int netip_prefix_bits(const NetipPrefix& p) {
    if (!netip_prefix_is_valid(p)) return -1;
    return p.bits;
}

inline std::string netip_prefix_string(const NetipPrefix& p) {
    if (!netip_prefix_is_valid(p)) return "invalid Prefix";
    return netip_addr_string(p.addr) + "/" + std::to_string(p.bits);
}

inline void write_value(std::ostream& out, const NetipPrefix& p) {
    out << netip_prefix_string(p);
}

inline void netip_mask_addr_bytes(const NetipAddr& ip, int bits, std::array<std::uint8_t,16>& out) {
    out.fill(0);
    if (!ip.valid) return;
    int nbytes = ip.is4 ? 4 : 16;
    int full = bits / 8;
    int rem = bits % 8;
    if (full > nbytes) full = nbytes;
    for (int i = 0; i < full; ++i) out[static_cast<std::size_t>(i)] = ip.addr[static_cast<std::size_t>(i)];
    if (rem != 0 && full < nbytes) {
        std::uint8_t mask = static_cast<std::uint8_t>(0xff << (8 - rem));
        out[static_cast<std::size_t>(full)] = static_cast<std::uint8_t>(ip.addr[static_cast<std::size_t>(full)] & mask);
    }
}

inline NetipPrefix netip_prefix_masked(const NetipPrefix& p) {
    if (!netip_prefix_is_valid(p)) return netip_prefix_invalid();
    std::array<std::uint8_t,16> bytes{};
    netip_mask_addr_bytes(p.addr, p.bits, bytes);
    NetipAddr ip;
    if (p.addr.is4) {
        std::array<std::uint8_t,4> a4{};
        for (int i = 0; i < 4; ++i) a4[static_cast<std::size_t>(i)] = bytes[static_cast<std::size_t>(i)];
        ip = netip_addr_from4(a4);
    } else {
        ip = netip_addr_from16(bytes);
        ip.zone = p.addr.zone; // preserve zone? Go Prefix keeps zone in addr; masking shouldn't create zone issues usually
    }
    NetipPrefix out;
    out.addr = ip;
    out.bits = p.bits;
    return out;
}

inline bool netip_prefix_contains(const NetipPrefix& p, const NetipAddr& ip) {
    if (!netip_prefix_is_valid(p)) return false;
    if (!netip_addr_is_valid(ip)) return false;
    // family must match (v4-mapped v6 is IPv6)
    if (p.addr.is4 != ip.is4) return false;
    if (p.addr.is6 != ip.is6) return false;
    std::array<std::uint8_t,16> pm{}, im{};
    netip_mask_addr_bytes(p.addr, p.bits, pm);
    netip_mask_addr_bytes(ip, p.bits, im);
    int nbytes = p.addr.is4 ? 4 : 16;
    for (int i = 0; i < nbytes; ++i) {
        if (pm[static_cast<std::size_t>(i)] != im[static_cast<std::size_t>(i)]) return false;
    }
    return true;
}

inline bool netip_prefix_is_single_ip(const NetipPrefix& p) {
    if (!netip_prefix_is_valid(p)) return false;
    return p.bits == netip_addr_bit_len(p.addr);
}

inline bool netip_prefix_overlaps(const NetipPrefix& p, const NetipPrefix& o) {
    if (!netip_prefix_is_valid(p) || !netip_prefix_is_valid(o)) return false;
    if (p.addr.is4 != o.addr.is4) return false;
    int minbits = p.bits < o.bits ? p.bits : o.bits;
    std::array<std::uint8_t,16> pm{}, om{};
    netip_mask_addr_bytes(p.addr, minbits, pm);
    netip_mask_addr_bytes(o.addr, minbits, om);
    int nbytes = p.addr.is4 ? 4 : 16;
    for (int i = 0; i < nbytes; ++i) {
        if (pm[static_cast<std::size_t>(i)] != om[static_cast<std::size_t>(i)]) return false;
    }
    return true;
}

inline std::tuple<NetipPrefix, Error> netip_parse_prefix(const std::string& s) {
    if (s.empty()) return std::make_tuple(netip_prefix_invalid(), new_error("netip.ParsePrefix(\"" + s + "\"): bad bits"));
    std::size_t slash = s.rfind('/');
    if (slash == std::string::npos) {
        return std::make_tuple(netip_prefix_invalid(), new_error("netip.ParsePrefix(\"" + s + "\"): no '/'"));
    }
    std::string as = s.substr(0, slash);
    std::string bs = s.substr(slash + 1);
    auto [ip, err] = netip_parse_addr(as);
    if (!err.is_nil()) {
        return std::make_tuple(netip_prefix_invalid(), new_error("netip.ParsePrefix(\"" + s + "\"): bad IP"));
    }
    if (bs.empty()) return std::make_tuple(netip_prefix_invalid(), new_error("netip.ParsePrefix(\"" + s + "\"): bad bits"));
    // parse bits: decimal, no sign, no leading +, allow leading zeros? Go is strict in some cases but be reasonable
    std::int64_t bits = 0;
    for (char c : bs) {
        if (c < '0' || c > '9') return std::make_tuple(netip_prefix_invalid(), new_error("netip.ParsePrefix(\"" + s + "\"): bad bits"));
        bits = bits * 10 + (c - '0');
        if (bits > 128) return std::make_tuple(netip_prefix_invalid(), new_error("netip.ParsePrefix(\"" + s + "\"): bad bits"));
    }
    int bl = netip_addr_bit_len(ip);
    if (bits < 0 || bits > bl) {
        return std::make_tuple(netip_prefix_invalid(), new_error("netip.ParsePrefix(\"" + s + "\"): bad bits"));
    }
    NetipPrefix p;
    p.addr = ip;
    p.bits = static_cast<int>(bits);
    return std::make_tuple(p, Error{});
}

inline NetipPrefix netip_must_parse_prefix(const std::string& s) {
    auto [p, err] = netip_parse_prefix(s);
    if (!err.is_nil()) panic(err.msg);
    return p;
}


} // namespace gocpp
