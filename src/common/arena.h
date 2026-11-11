#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace virex {

// region based allocator, good for stuff that dies together
// dont use this for anything gc needs to track, its separate from heap.cpp
class arena {
public:
    explicit arena(std::size_t chunk_size = 64 * 1024);
    ~arena();

    arena(const arena&) = delete;
    arena& operator=(const arena&) = delete;

    void* alloc(std::size_t size, std::size_t align = 8);
    void reset();
    std::size_t bytes_used() const { return used_total_; }

private:
    struct chunk {
        std::uint8_t* base;
        std::size_t size;
        std::size_t offset;
    };

    std::vector<chunk> chunks_;
    std::size_t chunk_size_;
    std::size_t used_total_ = 0;

    void add_chunk(std::size_t min_size);
};

}
// i dont remember writing this
// yes this is a hack
