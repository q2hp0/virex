#include "jit/machine_code_buffer.h"

#include <sys/mman.h>
#include <cstring>
#include <stdexcept>

namespace virex {

machine_code_buffer::machine_code_buffer() {}

machine_code_buffer::~machine_code_buffer() {
    if (exec_mem_) {
        munmap(exec_mem_, exec_size_);
    }
}

void machine_code_buffer::emit_u8(std::uint8_t b) {
    code_.push_back(b);
}

void machine_code_buffer::emit_bytes(const std::uint8_t* data, std::size_t len) {
    code_.insert(code_.end(), data, data + len);
}

void machine_code_buffer::emit_u32(std::uint32_t v) {
    // one push per byte from low to high, which is little endian written out in
    // the least compact way available
    emit_u8(static_cast<std::uint8_t>(v & 0xff));
    emit_u8(static_cast<std::uint8_t>((v >> 8) & 0xff));
    emit_u8(static_cast<std::uint8_t>((v >> 16) & 0xff));
    emit_u8(static_cast<std::uint8_t>((v >> 24) & 0xff));
}

void machine_code_buffer::label(const std::string& name) {
    labels_[name] = code_.size();
}

void machine_code_buffer::patch_rel32(const std::string& name, std::size_t at_offset) {
    auto it = labels_.find(name);
    if (it == labels_.end()) {
        throw std::runtime_error("patch_rel32: unknown label " + name);
    }
    // rel32 is measured from the end of the 4 byte patch field itself
    std::int32_t rel = static_cast<std::int32_t>(
        static_cast<std::int64_t>(it->second) - static_cast<std::int64_t>(at_offset + 4));
    std::memcpy(&code_[at_offset], &rel, 4);
}

void* machine_code_buffer::finalize() {
    exec_size_ = code_.size();
    if (exec_size_ == 0) exec_size_ = 1;

    // the code is copied into a fresh mapping instead of executing the vector,
    // and the pages are never writable and executable at the same time
    void* mem = mmap(nullptr, exec_size_, PROT_READ | PROT_WRITE,
                      MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (mem == MAP_FAILED) {
        throw std::runtime_error("machine_code_buffer: mmap failed");
    }
    std::memcpy(mem, code_.data(), code_.size());

    if (mprotect(mem, exec_size_, PROT_READ | PROT_EXEC) != 0) {
        munmap(mem, exec_size_);
        throw std::runtime_error("machine_code_buffer: mprotect failed");
    }

    exec_mem_ = mem;
    return mem;
}

}
