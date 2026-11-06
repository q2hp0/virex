#pragma once

#include "bytecode/program.h"

#include <string>

namespace virex {

program assemble(const std::string& source, const std::string& source_name = "inline");

}
