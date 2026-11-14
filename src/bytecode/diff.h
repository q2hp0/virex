#pragma once

#include "bytecode/program.h"

#include <cstddef>
#include <string>

namespace virex {

struct diff_options {
    // instructions of context around each change inside a function
    std::size_t context = 3;
};

struct diff_result {
    bool identical = true;
    std::string text;
};

// instruction level comparison of two verified programs. functions match by
// name, offsets stay out of the text so a shifted block is not a change, and
// the result reads like a unified diff but over instructions, not lines
diff_result diff_programs(const program& before, const program& after,
                          const std::string& before_label,
                          const std::string& after_label,
                          const diff_options& options = {});

}
