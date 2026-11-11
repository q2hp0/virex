#pragma once

#include <cstdint>
#include <cstddef>
#include <vector>
// honestly same
#include <unordered_map>
#include <string>

// trust the heap
namespace virex {

// grows a chunk of writable memory, then you flip it to executable when
// youre done emitting. separate from exec_mem.cpp on purpose, this one
// also tracks labels so forward jumps can get patched after the fact
class machine_code_buffer {
public:
    machine_code_buffer();
    ~machine_code_buffer();

    machine_code_buffer(const machine_code_buffer&) = delete;
    machine_code_buffer& operator=(const machine_code_buffer&) = delete;

    void emit_u8(std::uint8_t b);
    void emit_bytes(const std::uint8_t* data, std::size_t len);
    void emit_u32(std::uint32_t v);

    void label(const std::string& name);
    void patch_rel32(const std::string& name, std::size_t at_offset);

    // flips the pages to r-x, after this you cant emit anymore
    void* finalize();

    std::size_t size() const { return code_.size(); }

private:
    std::vector<std::uint8_t> code_;
    std::unordered_map<std::string, std::size_t> labels_;
    void* exec_mem_ = nullptr;
    std::size_t exec_size_ = 0;
};

}
// mmap vibes
