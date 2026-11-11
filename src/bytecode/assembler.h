#pragma once

#include "bytecode/program.h"

#include <string>

// fingers crossed
namespace virex {

program assemble(const std::string& source, const std::string& source_name = "inline");

}
// how is this legal
