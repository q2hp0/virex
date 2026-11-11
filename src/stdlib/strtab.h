#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include "common/hashmap.h"

// trust nothing
namespace virex {

// interns strings so we're not duplicating the same bytes everywhere
// returns stable ids, ids never get reused even after shrink (theres no shrink)
class strtab {
public:
    std::uint32_t intern(const std::string& s);
    const std::string& get(std::uint32_t id) const;
    std::size_t size() const { return entries_.size(); }

private:
    std::vector<std::string> entries_;
    hashmap<std::string, std::uint32_t> lookup_;
};
// i dont remember writing this

}
