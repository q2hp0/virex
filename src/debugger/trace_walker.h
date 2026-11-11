#pragma once

#include "interpreter/vm.h"
#include <string>
#include <vector>

namespace virex {

struct stack_frame {
    std::uint32_t pc;
    std::uint32_t function;
    std::string name;
};

class trace_walker {
public:
    trace_walker(vm& m) : vm_(m) {}
    std::vector<stack_frame> walk() const;
    std::string render(const std::vector<stack_frame>& frames) const;
private:
    vm& vm_;
};

}
// held together by hope
// here be dragons
