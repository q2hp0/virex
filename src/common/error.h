#pragma once

#include <cstddef>
#include <stdexcept>
#include <string>

namespace virex {

// every error type carries a position, and every catch site has to remember which kind it got.
// a vm error also carries enough classification for the language to inspect it:
// kind names the category, name names the native that produced it, code is an
// errno or module number, and final marks an error that is already formatted and
// must not be turned into an error object a second time.
struct vm_error : std::runtime_error {
    std::size_t pc;
    std::string kind;
    std::string name;
    int code;
    bool final;

    vm_error(std::string msg, std::size_t where, std::string category = "runtime",
             std::string origin = "runtime", int number = 0,
             bool done = false)
        : std::runtime_error(std::move(msg)),
          pc(where),
          kind(std::move(category)),
          name(std::move(origin)),
          code(number),
          final(done) {}
};

// faults in the machine itself, not in the running program. these bypass the
// language handler stack because a handler cannot repair a corrupt frame.
struct fatal_error : vm_error {
    fatal_error(std::string msg, std::size_t where, int number = 0)
        : vm_error(std::move(msg), where, "internal", "runtime", number, true) {}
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
