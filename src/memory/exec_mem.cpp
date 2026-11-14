#include "memory/exec_mem.h"

#include "common/error.h"
#include "memory/sys_mem.h"

#include <algorithm>
#include <utility>

namespace virex {

namespace {

std::size_t round_page(std::size_t n) {
    std::size_t p = vx_page_size();
    if (n == 0) {
        return p;
    }
    return ((n + p - 1) / p) * p;
}

}

exec_mem::exec_mem(std::size_t bytes) {
    // rounding to a page means a twenty byte block still reserves four kilobytes
    // and the rest of the page is nothing but padding
    size_ = round_page(bytes);
    data_ = static_cast<std::uint8_t*>(vx_mem_map(size_));
    if (data_ == nullptr) {
        throw allocation_error("cannot map executable memory");
    }
}

exec_mem::~exec_mem() {
    release();
}

exec_mem::exec_mem(exec_mem&& other) noexcept
    : data_(other.data_), size_(other.size_), executable_(other.executable_) {
    other.data_ = nullptr;
    other.size_ = 0;
    other.executable_ = false;
}

exec_mem& exec_mem::operator=(exec_mem&& other) noexcept {
    if (this != &other) {
        release();
        data_ = other.data_;
        size_ = other.size_;
        executable_ = other.executable_;
        other.data_ = nullptr;
        other.size_ = 0;
        other.executable_ = false;
    }
    return *this;
}

void exec_mem::seal() {
    if (data_ == nullptr) {
        throw allocation_error("executable memory is empty");
    }
    if (executable_) {
        return;
    }
    // the flush runs before the pages turn executable, which on x86 is mostly
    // ceremony and on the other targets is the difference between code and data
    vx_clear_icache(data_, size_);
    if (vx_mem_make_exec(data_, size_) != 0) {
        throw allocation_error("cannot make memory executable");
    }
    executable_ = true;
}

void exec_mem::release() {
    if (data_ != nullptr) {
        vx_mem_unmap(data_, size_);
        data_ = nullptr;
        size_ = 0;
        executable_ = false;
    }
}

}
