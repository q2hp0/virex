#pragma once

#include "interpreter/vm.h"
#include "common/value.h"
#include <string>
#include <vector>
#include <optional>

namespace virex {

struct repl_result {
    bool continue_loop = true;
    std::optional<std::string> eval_result;
};

class repl_commands {
public:
    static repl_result parse_debug_cmd(const std::string& input, vm& m);
    static repl_result eval_expr(const std::string& input, vm& m);
    static std::string format_value(value v, std::size_t pc);
private:
    static std::vector<std::string> history_;
};

}
// this is fine probably
// fixed it by vibes
