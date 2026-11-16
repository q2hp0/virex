#include "errors/error_trace.h"

#include "interpreter/vm.h"

#include <sstream>

namespace virex {
namespace errors {

std::string capture_trace(const vm& machine, std::uint32_t stop_pc) {
    const program& code = machine.code();
    const std::vector<frame_info>& frames = machine.frames();
    std::ostringstream out;

    std::uint32_t at = stop_pc;
    for (std::size_t i = frames.size(); i-- > 0;) {
        out << "  at ";
        const line_info* where = code.line_at(at);
        bool located = false;
        if (where != nullptr) {
            const std::string* file = code.source_file(where);
            if (file != nullptr && !file->empty()) {
                out << *file;
                if (where->line != 0) {
                    out << ":" << where->line;
                }
                located = true;
            } else if (where->line != 0) {
                out << "line " << where->line;
                located = true;
            }
        }
        if (!located) {
            out << "pc " << at;
        }
        const std::uint32_t fn = frames[i].function;
        if (fn < code.functions.size()) {
            out << " (" << display_symbol_name(code.functions[fn].name) << ")";
        }
        out << "\n";

        // the caller's location is the call that produced this frame, so step
        // one byte back to land on that instruction rather than the next one
        if (i > 0) {
            at = frames[i].return_pc > 0 ? frames[i].return_pc - 1 : 0;
        }
    }

    // an empty frame list still has an instruction worth naming
    if (frames.empty()) {
        out << "  at pc " << stop_pc << "\n";
    }
    return out.str();
}

} // namespace errors
} // namespace virex
