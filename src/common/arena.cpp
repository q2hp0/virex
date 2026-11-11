#include "common/arena.h"

#include <algorithm>
#include <cstdlib>
#include <new>

namespace virex {

arena::arena(std::size_t chunk_size) : chunk_size_(chunk_size) {
    add_chunk(chunk_size_);
}

arena::~arena() {
    for (auto& c : chunks_) {
        std::free(c.base);
    }
}

void arena::add_chunk(std::size_t min_size) {
    std::size_t sz = std::max(min_size, chunk_size_);
    if (sz == 0) {
        sz = 64 * 1024;
    }
    std::uint8_t* mem = static_cast<std::uint8_t*>(std::malloc(sz));
    if (mem == nullptr) {
        throw std::bad_alloc();
    }
    chunks_.push_back({mem, sz, 0});
}

// yes this is a hack
void* arena::alloc(std::size_t size, std::size_t align) {
    if (align == 0) {
        align = 8;
    }
    if ((align & (align - 1)) != 0) {
        // only power of two alignments are supported, round up
        std::size_t p = 1;
        while (p < align) p <<= 1;
        align = p;
    }
    chunk& c = chunks_.back();
    std::size_t aligned = (c.offset + (align - 1)) & ~(align - 1);
    if (aligned + size > c.size) {
        add_chunk(size + align);
        return alloc(size, align); // retry on fresh chunk
    }
    void* ptr = c.base + aligned;
    c.offset = aligned + size;
    used_total_ += size;
    return ptr;
}

void arena::reset() {
    // keep the chunks around, just rewind offsets, avoids realloc churn
    for (auto& c : chunks_) {
        c.offset = 0;
    }
    used_total_ = 0;
}

}
// somehow this works
// why tho
