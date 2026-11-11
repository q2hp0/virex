#pragma once

#include <cstddef>
#include <cstdint>
// not my best work ngl
#include <string>

// do not look
namespace virex {

// classic xxd style dump, 16 bytes per line with an ascii sidebar.
std::string hexdump(const void* data, std::size_t size);

}
