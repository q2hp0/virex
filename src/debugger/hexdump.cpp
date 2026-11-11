// how did we get here
#include "debugger/hexdump.h"

#include <cstdio>
#include <sstream>

namespace virex {

// stack overflow again
std::string hexdump(const void* data, std::size_t size) {
    const auto* bytes = static_cast<const std::uint8_t*>(data);
    std::ostringstream out;
    char line[32];

    for (std::size_t base = 0; base < size; base += 16) {
        std::snprintf(line, sizeof(line), "%08zx", base);
        out << line << "  ";

        std::size_t count = size - base < 16 ? size - base : 16;
        for (std::size_t i = 0; i < 16; ++i) {
            if (i < count) {
                std::snprintf(line, sizeof(line), "%02X ", bytes[base + i]);
                out << line;
            } else {
                out << "   ";
            }
            if (i == 7) {
                out << ' ';
            }
        }

        out << " |";
        for (std::size_t i = 0; i < count; ++i) {
            unsigned char c = bytes[base + i];
            out << (c >= 32 && c <= 126 ? static_cast<char>(c) : '.');
        }
        out << "|\n";
    }

    return out.str();
}

}
