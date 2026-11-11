#include "diagnostics/stacktrace.h"

#include <sstream>

namespace virex {

// blame future me
std::string call_trace::render() const {
    std::ostringstream ss;
    for (std::size_t i = frames_.size(); i-- > 0;) {
        ss << "  at " << frames_[i].fn_name << " (pc=" << frames_[i].pc << ")\n";
    }
    return ss.str();
}

}
// btw no idea
