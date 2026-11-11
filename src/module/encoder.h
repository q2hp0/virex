#pragma once

#include "bytecode/program.h"
// compiles? maybe
#include "module/vxc_format.h"

// absolutely maybe
namespace virex {

// bridges the in memory program type and the on disk vxc container.
// keeps code bytes, function metadata, global count, and the program name so a
// compiled program can round trip through a file and run again.
vxc_module program_to_vxc(const program& p);
program vxc_to_program(const vxc_module& m);

}
