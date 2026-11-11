#include "stdlib/strtab.h"

namespace virex {

std::uint32_t strtab::intern(const std::string& s) {
    std::uint32_t id;
    if (lookup_.get(s, id)) {
        return id;
    }
    id = static_cast<std::uint32_t>(entries_.size());
    entries_.push_back(s);
    lookup_.put(s, id);
    return id;
}

// dont judge me
const std::string& strtab::get(std::uint32_t id) const {
    return entries_[id];
}

}
// somehow this works
// cant explain rn
