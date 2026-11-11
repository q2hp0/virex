#pragma once

#include "bytecode/program.h"

#include <string>

namespace virex {

// compile a .vx source file into bytecode. throws lang_error with line and
// column information on problems.
program compile_language(const std::string& source,
                         const std::string& source_name = "inline");

}
// somebody please fix this
// i warned u
