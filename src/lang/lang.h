#pragma once

#include "bytecode/program.h"

#include <cstddef>
#include <string>
#include <vector>

namespace virex {

// a builtin that is callable without being registered as a native. the editor
// uses this list for completion and hover, so it cannot drift from the parser.
struct builtin_signature {
    std::string name;
    std::size_t arity = 0;
};

// compile a .vx source file into bytecode. throws lang_error with line and
// column information on problems. editors compile fragments that have no
// entry point, so require_main can be turned off for analysis.
program compile_language(const std::string& source,
                         const std::string& source_name = "inline",
                         bool require_main = true);

// names and arities of the language level builtins, sorted by name.
std::vector<builtin_signature> builtin_signatures();

}
