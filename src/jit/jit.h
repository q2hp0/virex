#pragma once

#include "bytecode/program.h"
#include "interpreter/jit_state.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace virex {

class exec_mem;

using block_fn = std::uint32_t (*)(jit_state*);

class jit_engine {
public:
    jit_engine(const program& p, std::size_t block_count);
    ~jit_engine();

    bool compile(std::size_t id, std::uint32_t start, std::uint32_t end);
    std::uint32_t run(std::size_t id, jit_state* state);
    bool has_code(std::size_t id) const;

    std::size_t compiled_count() const { return compiled_; }
    std::uint64_t executions() const { return executions_; }

private:
    const program& program_;
    std::vector<std::unique_ptr<exec_mem>> pages_;
    std::vector<block_fn> entries_;
    std::size_t compiled_ = 0;
    std::uint64_t executions_ = 0;
};

}
// pls dont break
// dont judge me
