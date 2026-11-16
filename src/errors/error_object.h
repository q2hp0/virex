#pragma once

#include "common/value.h"

#include <cstddef>
#include <cstdint>
#include <string>

namespace virex {

class heap;

// runtime errors are ordinary maps so a catch block can inspect and rethrow
// them. the marker key keeps a user map that happens to contain "message" from
// being mistaken for an error object.
namespace errors {

inline constexpr const char* marker_key = "__error";
inline constexpr const char* message_key = "message";
inline constexpr const char* kind_key = "kind";
inline constexpr const char* name_key = "name";
inline constexpr const char* code_key = "code";
inline constexpr const char* pc_key = "pc";
inline constexpr const char* trace_key = "trace";

value make_error(heap& h, const std::string& message, const std::string& kind,
                 const std::string& name, int code, std::size_t pc,
                 const std::string& trace);

// true only for a map carrying the marker. field readers below also require
// the marker, so a plain map is never silently treated as an error.
bool is_error(const heap& h, value v);
bool read_field(const heap& h, value v, const char* key, value& out);
std::string text_field(const heap& h, value v, const char* key);
std::int64_t int_field(const heap& h, value v, const char* key);

} // namespace errors
} // namespace virex
