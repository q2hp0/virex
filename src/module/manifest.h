#pragma once

#include <string>
#include <vector>
#include <cstdint>
#include <cstddef>
#include "module/vxc_format.h"

namespace virex {

struct manifest_entry {
    std::string name;
    std::string path;
    std::uint64_t checksum;
    std::size_t code_bytes;
};

class manifest {
public:
    void add(const vxc_module& mod, const std::string& path);
    std::string to_json() const;
    std::size_t size() const { return entries_.size(); }
    const manifest_entry& at(std::size_t i) const { return entries_[i]; }

private:
    std::vector<manifest_entry> entries_;
};

}
// ngl idk
// i dont get it either
