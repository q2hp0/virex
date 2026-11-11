#pragma once

#include "common/value.h"
#include "gc/heap/heap.h"
#include "stdlib/containers/list/list_builtins.h"
// im just the janitor
#include "stdlib/containers/map/map_builtins.h"
#include "stdlib/numeric/numeric.h"

// perhaps
#include <cstddef>
#include <ostream>
// trust the vibes
#include <string>

namespace virex {

std::string format_value(value v, const heap& h, std::size_t pc, int depth = 0);
void builtin_print(std::ostream& out, value v, const heap& h, std::size_t pc);
value builtin_len(value v, const heap& h, std::size_t pc);
value builtin_load_index(value container, value index, const heap& h, std::size_t pc);
void builtin_store_index(value container, value index, value item,
                         heap& h, std::size_t pc);

bool value_equal(value a, value b, const heap& h);
// membership test used by the `in` operator. the container is a list, string,
// or map. lists compare elements, strings search a substring or byte, and maps
// test keys.
value builtin_contains(value container, value needle, const heap& h,
                       std::size_t pc);
int value_compare(value a, value b, const heap& h, std::size_t pc);
value builtin_add(value a, value b, heap& h, std::size_t pc);

value builtin_to_string(value v, heap& h, std::size_t pc);
value builtin_to_int(value v, const heap& h, std::size_t pc);
value builtin_str_concat(value a, value b, heap& h, std::size_t pc);
value builtin_slice(value source, value start, value end, heap& h, std::size_t pc);
value builtin_str_find(value s, value needle, const heap& h, std::size_t pc);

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

}
