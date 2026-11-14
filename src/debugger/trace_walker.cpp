#include "debugger/trace_walker.h"

#include <sstream>

namespace virex {

std::vector<stack_frame> trace_walker::walk(std::uint32_t stop_pc) const {
    std::vector<stack_frame> out;
    const program& code = vm_.code();
    const std::vector<frame_info>& frames = vm_.frames();

    std::uint32_t at = stop_pc;
    for (std::size_t i = frames.size(); i-- > 0;) {
        stack_frame row;
        row.pc = at;
        row.function = frames[i].function;
        if (row.function < code.functions.size()) {
            row.name = code.functions[row.function].name;
        }
        const line_info* where = code.line_at(at);
        if (where != nullptr) {
            row.line = where->line;
            const std::string* file = code.source_file(where);
            if (file != nullptr) {
                row.file = *file;
            }
        }
        out.push_back(std::move(row));

        // the next row out is the caller, and its own location is the call
        // that brought us here. step back one byte so the line lookup lands on
        // that call rather than on whatever follows it
        if (i > 0) {
            at = frames[i].return_pc > 0 ? frames[i].return_pc - 1 : 0;
        }
    }

    // a machine without frames can still fail on its entry instruction
    if (out.empty()) {
        stack_frame row;
        row.pc = stop_pc;
        const function_info* f = code.function_at(stop_pc);
        if (f != nullptr) {
            row.function = static_cast<std::uint32_t>(f - code.functions.data());
            row.name = f->name;
        }
        const line_info* where = code.line_at(stop_pc);
        if (where != nullptr) {
            row.line = where->line;
            const std::string* file = code.source_file(where);
            if (file != nullptr) {
                row.file = *file;
            }
        }
        out.push_back(std::move(row));
    }
    return out;
}

std::string trace_walker::render(const std::vector<stack_frame>& frames) const {
    std::ostringstream out;
    for (const auto& row : frames) {
        out << "  at ";
        if (!row.file.empty()) {
            out << row.file;
            if (row.line != 0) {
                out << ":" << row.line;
            }
        } else if (row.line != 0) {
            out << "line " << row.line;
        } else {
            out << "pc " << row.pc;
        }
        if (!row.name.empty()) {
            out << " (" << display_symbol_name(row.name) << ")";
        }
        out << "\n";
    }
    return out.str();
}

} // namespace virex
