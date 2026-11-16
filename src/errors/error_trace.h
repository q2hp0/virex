#pragma once

#include <cstdint>
#include <string>

namespace virex {

class vm;

namespace errors {

// captures the live call stack as text at the moment an error is raised. a
// caught error keeps this snapshot even after the frames that produced it are
// gone, which is the part a plain message loses.
std::string capture_trace(const vm& machine, std::uint32_t stop_pc);

} // namespace errors
} // namespace virex
