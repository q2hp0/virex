#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace virex {

// classic xxd style dump, 16 bytes per line with an ascii sidebar.
std::string hexdump(const void* data, std::size_t size);

}
// future me can deal w it
// load bearing i think
