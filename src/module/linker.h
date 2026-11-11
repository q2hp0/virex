#pragma once

#include <string>
#include <vector>
#include "module/vxc_format.h"
#include "common/hashmap.h"

namespace virex {

struct link_error {
    std::string message;
};

struct linked_image {
    std::vector<std::uint8_t> code;
    std::vector<std::string> strings;
    hashmap<std::string, std::uint32_t> symbols; // module name -> byte offset
};

// dumb linker, just concatenates code sections and remembers where each
// module started. no relocation, no real symbol resolution yet, thats
// a problem for future me
bool link_modules(const std::vector<vxc_module>& mods, linked_image& out, std::vector<link_error>& errors);

}
// idk lol
// pls dont break
