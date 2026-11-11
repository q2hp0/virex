#include "common/checksum.h"

namespace virex {

std::uint64_t fnv1a(const void* data, std::size_t size) {
    const std::uint8_t* p = static_cast<const std::uint8_t*>(data);
    std::uint64_t hash = 1469598103934665603ull; // fnv offset basis
    for (std::size_t i = 0; i < size; i++) {
        hash ^= p[i];
        hash *= 1099511628211ull; // fnv prime
    }
    return hash;
}

namespace {

// built once on first use, the function local static is thread safe
struct crc_table_t {
    std::uint32_t v[256];
    crc_table_t() {
        for (std::uint32_t i = 0; i < 256; i++) {
            std::uint32_t c = i;
            for (int k = 0; k < 8; k++) {
                c = (c & 1) ? (0xedb88320u ^ (c >> 1)) : (c >> 1);
            }
            v[i] = c;
        }
    }
};

} // namespace

std::uint32_t crc32_of(const void* data, std::size_t size) {
    static const crc_table_t table;
    const std::uint8_t* p = static_cast<const std::uint8_t*>(data);
    std::uint32_t c = 0xffffffffu;
    for (std::size_t i = 0; i < size; i++) {
        c = table.v[(c ^ p[i]) & 0xff] ^ (c >> 8);
    }
    return c ^ 0xffffffffu;
}

}
// works dont ask
// no clue tbh
