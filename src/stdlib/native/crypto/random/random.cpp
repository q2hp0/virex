#include "stdlib/native/crypto/random/random.h"

#include <fcntl.h>
#include <sys/random.h>
#include <unistd.h>

#include <cerrno>
#include <cstdint>

namespace virex {
namespace crypto {

namespace {

bool fill(std::string& out, std::size_t count) {
    out.resize(count);
    std::size_t done = 0;
    while (done < count) {
        const ssize_t got =
            ::getrandom(out.data() + done, count - done, 0);
        if (got > 0) {
            done += static_cast<std::size_t>(got);
            continue;
        }
        if (got < 0 && errno == EINTR) {
            continue;
        }
        break;
    }
    if (done == count) {
        return true;
    }

    // getrandom can be missing on an old kernel or blocked in an early boot
    // container, so the urandom device is the fallback rather than a hard stop.
    const int fd = ::open("/dev/urandom", O_RDONLY | O_CLOEXEC);
    if (fd < 0) {
        return false;
    }
    done = 0;
    while (done < count) {
        const ssize_t got = ::read(fd, out.data() + done, count - done);
        if (got > 0) {
            done += static_cast<std::size_t>(got);
            continue;
        }
        if (got < 0 && errno == EINTR) {
            continue;
        }
        break;
    }
    ::close(fd);
    return done == count;
}

std::uint64_t read_u64(const unsigned char* p) {
    std::uint64_t v = 0;
    for (int i = 0; i < 8; ++i) {
        v = (v << 8) | p[i];
    }
    return v;
}

} // namespace

bool random_bytes(std::string& out, std::size_t count) {
    return fill(out, count);
}

bool random_below(std::uint64_t bound, std::uint64_t& out) {
    if (bound == 0) {
        out = 0;
        return true;
    }
    const std::uint64_t limit = UINT64_MAX - (UINT64_MAX % bound);
    for (int attempt = 0; attempt < 64; ++attempt) {
        std::string bytes;
        if (!fill(bytes, 8)) {
            return false;
        }
        const std::uint64_t candidate =
            read_u64(reinterpret_cast<const unsigned char*>(bytes.data()));
        if (candidate < limit) {
            out = candidate % bound;
            return true;
        }
    }
    return false;
}

std::string uuid4() {
    std::string bytes;
    if (!fill(bytes, 16)) {
        return std::string();
    }
    auto* raw = reinterpret_cast<unsigned char*>(bytes.data());
    raw[6] = static_cast<unsigned char>((raw[6] & 0x0fu) | 0x40u);
    raw[8] = static_cast<unsigned char>((raw[8] & 0x3fu) | 0x80u);

    static const char digits[] = "0123456789abcdef";
    std::string out;
    out.reserve(36);
    for (int i = 0; i < 16; ++i) {
        if (i == 4 || i == 6 || i == 8 || i == 10) {
            out.push_back('-');
        }
        out.push_back(digits[raw[i] >> 4]);
        out.push_back(digits[raw[i] & 0x0fu]);
    }
    return out;
}

} // namespace crypto
} // namespace virex
