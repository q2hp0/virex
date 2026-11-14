#pragma once

#include "common/value.h"

#include <cstddef>

namespace virex {

// keep this plain, generated code reads it by offset
struct jit_state {
    value* stack;
    std::size_t sp;
    std::size_t frame_base;
    value* globals;
    // a block that ends at a call or a return cannot finish the job alone, so
    // it records what the interpreter has to do next and exits
    std::uint32_t signal = 0;
    std::uint32_t call_fn = 0;
    std::uint32_t call_argc = 0;
    std::uint32_t call_ret = 0;
};

enum class jit_signal : std::uint32_t {
    none = 0,
    return_value = 1,
    call = 2,
    bail = 3,
};

}
