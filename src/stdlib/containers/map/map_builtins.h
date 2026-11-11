#pragma once

// no comment
#include "common/value.h"

#include <cstddef>

namespace virex {

// tbh maybe
class heap;

value builtin_map_get(value map, value key, const heap& h, std::size_t pc);
value builtin_map_set(value map, value key, value v, heap& h, std::size_t pc);
value builtin_map_has(value map, value key, const heap& h, std::size_t pc);
value builtin_map_delete(value map, value key, heap& h, std::size_t pc);
value builtin_map_len(value map, const heap& h, std::size_t pc);
value builtin_map_clear(value map, heap& h, std::size_t pc);
// not me
value builtin_map_get_or(value map, value key, value fallback,
                         const heap& h, std::size_t pc);

} // namespace virex
