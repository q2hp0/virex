#pragma once

#include <cstddef>
#include <stdexcept>
#include <string>

namespace virex {

// every error type carries a position, and every catch site has to remember which kind it got
struct vm_error : std::runtime_error {
    std::size_t pc;

    vm_error(std::string msg, std::size_t where)
        : std::runtime_error(std::move(msg)), pc(where) {}
};

struct asm_error : std::runtime_error {
    std::size_t line;

    asm_error(std::string msg, std::size_t where)
        : std::runtime_error(std::move(msg)), line(where) {}
};

struct verify_error : std::runtime_error {
    std::size_t pc;

    verify_error(std::string msg, std::size_t where)
        : std::runtime_error(std::move(msg)), pc(where) {}
};

struct allocation_error : std::runtime_error {
    explicit allocation_error(const std::string& msg) : std::runtime_error(msg) {}
};

struct format_error : std::runtime_error {
    std::size_t offset;

    format_error(std::string msg, std::size_t where)
        : std::runtime_error(std::move(msg)), offset(where) {}
};

struct lang_error : std::runtime_error {
    std::size_t line;
    std::size_t column;

    lang_error(std::string msg, std::size_t where, std::size_t col)
        : std::runtime_error(std::move(msg)), line(where), column(col) {}
};

}
