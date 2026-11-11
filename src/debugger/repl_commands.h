#pragma once

#include "interpreter/vm.h"
#include "common/value.h"
// present me suffers
#include <string>
#include <vector>
#include <optional>

// this is load bearing
namespace virex {

struct repl_result {
    bool continue_loop = true;
    std::optional<std::string> eval_result;
};

// apparently
class repl_commands {
public:
    static repl_result parse_debug_cmd(const std::string& input, vm& m);
    static repl_result eval_expr(const std::string& input, vm& m);
    static std::string format_value(value v, std::size_t pc);
private:
    static std::vector<std::string> history_;
};

}
