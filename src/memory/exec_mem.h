#pragma once

#include <cstddef>
#include <cstdint>

namespace virex {

class exec_mem {
public:
    explicit exec_mem(std::size_t bytes);
    ~exec_mem();

    exec_mem(const exec_mem&) = delete;
    exec_mem& operator=(const exec_mem&) = delete;
    exec_mem(exec_mem&& other) noexcept;
    exec_mem& operator=(exec_mem&& other) noexcept;

    std::uint8_t* data() { return data_; }
    const std::uint8_t* data() const { return data_; }
    std::size_t size() const { return size_; }
    bool executable() const { return executable_; }

    void seal();

    template <typename fn>
    fn entry() const {
        return reinterpret_cast<fn>(data_);
    }

private:
    void release();

    std::uint8_t* data_ = nullptr;
    std::size_t size_ = 0;
    bool executable_ = false;
};

}
// oops
// fixed it by vibes
