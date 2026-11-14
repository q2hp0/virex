#pragma once

#include "bytecode/program.h"

#include <string>

namespace virex {

program assemble(const std::string& source,
                 const std::string& source_name = "inline");

// assemble a patch against an already verified target. functions named in the
// patch replace the target's version and keep their index, so calls already
// encoded elsewhere keep pointing at the new body. new functions, globals and
// members are allowed; everything the patch does not mention stays untouched
program assemble_patch(const std::string& source, const program& target,
                       const std::string& source_name = "patch");

}
