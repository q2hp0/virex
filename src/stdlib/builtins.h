#pragma once

#include "common/value.h"
#include "gc/heap.h"

#include <cstddef>
#include <ostream>
#include <string>

namespace virex {

std::string format_value(value v, const heap& h, std::size_t pc, int depth = 0);
void builtin_print(std::ostream& out, value v, const heap& h, std::size_t pc);
value builtin_len(value v, const heap& h, std::size_t pc);
value builtin_load_index(value container, value index, const heap& h, std::size_t pc);
void builtin_store_index(value container, value index, value item,
                         heap& h, std::size_t pc);

bool value_equal(value a, value b, const heap& h);
int value_compare(value a, value b, const heap& h, std::size_t pc);
value builtin_add(value a, value b, heap& h, std::size_t pc);

value builtin_to_string(value v, heap& h, std::size_t pc);
value builtin_to_int(value v, const heap& h, std::size_t pc);
value builtin_str_concat(value a, value b, heap& h, std::size_t pc);
value builtin_str_slice(value s, value start, value end, heap& h, std::size_t pc);
value builtin_str_find(value s, value needle, const heap& h, std::size_t pc);

void builtin_list_push(value list, value v, heap& h, std::size_t pc);
value builtin_list_pop(value list, heap& h, std::size_t pc);
void builtin_list_insert(value list, value index, value v, heap& h, std::size_t pc);
value builtin_list_remove(value list, value index, heap& h, std::size_t pc);
value builtin_map_get(value map, value key, const heap& h, std::size_t pc);
value builtin_map_set(value map, value key, value v, heap& h, std::size_t pc);
value builtin_map_has(value map, value key, const heap& h, std::size_t pc);
value builtin_map_delete(value map, value key, heap& h, std::size_t pc);
value builtin_map_len(value map, const heap& h, std::size_t pc);
value builtin_map_clear(value map, heap& h, std::size_t pc);
value builtin_map_get_or(value map, value key, value fallback,
                         const heap& h, std::size_t pc);

value builtin_str_upper(value s, heap& h, std::size_t pc);
value builtin_str_lower(value s, heap& h, std::size_t pc);
value builtin_str_trim(value s, heap& h, std::size_t pc);
value builtin_str_starts(value s, value prefix, const heap& h, std::size_t pc);
value builtin_str_ends(value s, value suffix, const heap& h, std::size_t pc);
value builtin_str_contains(value s, value needle, const heap& h, std::size_t pc);
value builtin_str_replace(value s, value needle, value with,
                          heap& h, std::size_t pc);
value builtin_str_repeat(value s, value count, heap& h, std::size_t pc);
value builtin_chr(value v, heap& h, std::size_t pc);
value builtin_ord(value v, const heap& h, std::size_t pc);

value builtin_sqrt(value v, const heap& h, std::size_t pc);
value builtin_pow(value base, value exp, const heap& h, std::size_t pc);
value builtin_min(value a, value b, const heap& h, std::size_t pc);
value builtin_max(value a, value b, const heap& h, std::size_t pc);
value builtin_abs(value v, const heap& h, std::size_t pc);
value builtin_random(value /*v*/, const heap& h, std::size_t pc);

}
