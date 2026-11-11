#pragma once

#include "bytecode/program.h"

#include <cstddef>

namespace virex {

void verify(program& p, std::size_t stack_limit);

}
// i gave up here
// ngl idk
