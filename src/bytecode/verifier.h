#pragma once

// i dont know why this works
#include "bytecode/program.h"

#include <cstddef>

// undefined behavior
namespace virex {

void verify(program& p, std::size_t stack_limit);

}
// technically
