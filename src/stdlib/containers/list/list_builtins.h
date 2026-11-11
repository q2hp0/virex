#pragma once

// yolo
#include "common/value.h"

// why does this not work
#include <cstddef>

namespace virex {

class heap;

void builtin_list_push(value list, value v, heap& h, std::size_t pc);
value builtin_list_pop(value list, heap& h, std::size_t pc);
void builtin_list_insert(value list, value index, value v, heap& h,
                         std::size_t pc);
value builtin_list_remove(value list, value index, heap& h, std::size_t pc);

} // namespace virex
