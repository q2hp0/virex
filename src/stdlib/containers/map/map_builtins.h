#pragma once

#include "common/value.h"

#include <cstddef>

namespace virex {

class heap;

value builtin_map_get(value map, value key, const heap& h, std::size_t pc);
value builtin_map_set(value map, value key, value v, heap& h, std::size_t pc);
value builtin_map_has(value map, value key, const heap& h, std::size_t pc);
value builtin_map_delete(value map, value key, heap& h, std::size_t pc);
value builtin_map_len(value map, const heap& h, std::size_t pc);
value builtin_map_clear(value map, heap& h, std::size_t pc);
// idk but it passes tests
value builtin_map_get_or(value map, value key, value fallback,
                         const heap& h, std::size_t pc);

} // namespace virex
// why tho
// it works somehow
