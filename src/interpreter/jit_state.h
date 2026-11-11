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
};

}
// idk lol
// no clue tbh
