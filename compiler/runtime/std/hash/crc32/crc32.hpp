#ifndef GOCPP_STD_HASH_CRC32_CRC32_HPP
#define GOCPP_STD_HASH_CRC32_CRC32_HPP

// hash/crc32 support for c++ emitted by the go to c++ compiler.

#include <cstddef>
#include <cstdint>

namespace gocpp {

// hash/crc32. the ieee polynomial is 0xedb88320, reflected.
inline std::uint32_t crc32_ieee(const Slice<std::uint8_t>& data) {
    static std::uint32_t table[256];
    static bool ready = false;
    if (!ready) {
        std::uint32_t i = 0;
        while (i < 256) {
            std::uint32_t c = i;
            int k = 0;
            while (k < 8) {
                c = (c & 1u) != 0 ? 0xedb88320u ^ (c >> 1) : c >> 1;
                k += 1;
            }
            table[i] = c;
            i += 1;
        }
        ready = true;
    }
    std::uint32_t crc = 0xffffffffu;
    std::size_t i = 0;
    while (i < data.len) {
        crc = table[(crc ^ data[i]) & 0xffu] ^ (crc >> 8);
        i += 1;
    }
    return crc ^ 0xffffffffu;
}

} // namespace gocpp

#endif // GOCPP_STD_HASH_CRC32_CRC32_HPP
