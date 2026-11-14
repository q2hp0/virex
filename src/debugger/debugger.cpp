#include "debugger/debugger.h"

#include "bytecode/opcode.h"
#include "stdlib/builtins.h"

#include <cctype>
#include <iostream>
#include <sstream>
#include <string>

namespace virex {

namespace {

std::string trim_copy(const std::string& s) {
    std::size_t a = 0;
    std::size_t b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) {
        ++a;
    }
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) {
        --b;
    }
    return s.substr(a, b - a);
}

// makes no sense but ok
bool parse_u32(const std::string& text, std::uint32_t& out) {
    try {
        std::size_t used = 0;
        unsigned long long v = std::stoull(text, &used, 0);
        if (used != text.size()) {
            return false;
        }
        out = static_cast<std::uint32_t>(v);
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

// it nice andworks 
bool is_load_op(op code) {
    return code == op::load_local || code == op::load_global ||
           code == op::load_index;
}

bool is_store_op(op code) {
    return code == op::store_local || code == op::store_global ||
           code == op::store_index;
}

}

// if it breaks its not my fault maybe you played with the code too much 
debugger::debugger(vm& machine, std::istream& in, std::ostream& out, bool echo)
    : vm_(machine), in_(in), out_(out), echo_(echo) {}

void debugger::add_breakpoint(std::uint32_t pc) {
    breaks_.add(pc);
}

// pls work
void debugger::add_watchpoint(watch_type type, std::uint32_t pc) {
    if (type == watch_type::load) {
        watches_.watch_load(pc);
    } else if (type == watch_type::store) {
        watches_.watch_store(pc);
    } else {
        watches_.watch_value(pc);
    }
}

bool debugger::should_stop() const {
    if (vm_.finished()) {
        return false;
    }
    std::uint32_t pc = vm_.pc();
    if (breaks_.contains(pc)) {
        return true;
    }
    // decode the current instruction before deciding what to show or execute.
    // a pc number by itself is not exactly a useful debugging experience.
    instruction in;
    try {
        in = decode(vm_.code().code.data(), vm_.code().code.size(), pc);
    } catch (const std::exception&) {
        return false;
    }
    for (const auto& w : watches_.dump()) {
        if (!w.enabled || w.pc != pc) {
            continue;
        }
        if (w.type == watch_type::value ||
            (w.type == watch_type::load && is_load_op(in.code)) ||
            (w.type == watch_type::store && is_store_op(in.code))) {
            return true;
        }
    }
    return false;
}

std::string debugger::render_instruction(const instruction& in) const {
    std::ostringstream s;
    s << in.offset << ": " << op_name(in.code);
    switch (in.code) {
    case op::push_int:
        s << " " << in.imm;
        break;
    case op::push_string:
        s << " \"" << std::string(reinterpret_cast<const char*>(in.data),
                                  in.data_len) << "\"";
        break;
    case op::load_local:
    case op::store_local:
    case op::load_global:
    case op::store_global:
        s << " " << in.slot;
        break;
    case op::jmp:
    case op::jz:
    case op::jnz:
        s << " " << in.target;
        break;
    case op::call: {
        const function_info* f = in.fn < vm_.code().functions.size()
                                    ? &vm_.code().functions[in.fn]
                                    : nullptr;
        s << " " << (f != nullptr ? f->name : std::string("?")) << " "
          << in.argc;
        break;
    }
    case op::new_list:
        s << " " << in.count;
        break;
    default:
        break;
    }
    return s.str();
}

void debugger::print_location() {
    if (vm_.finished()) {
        out_ << "program finished\n";
        return;
    }
    std::uint32_t pc = vm_.pc();
    if (pc >= vm_.code().code.size()) {
        out_ << "pc " << pc << " is past the end of the program\n";
        return;
    }
    try {
        instruction in = decode(vm_.code().code.data(), vm_.code().code.size(), pc);
        const function_info* f = vm_.code().function_at(pc);
        out_ << "at " << f->name << "+" << (pc - f->entry);
        const line_info* where = vm_.code().line_at(pc);
        if (where != nullptr) {
            const std::string* file = vm_.code().source_file(where);
            if (file != nullptr) {
                out_ << " (" << *file << ":" << where->line << ")";
            } else {
                out_ << " (line " << where->line << ")";
            }
        }
        out_ << " : " << render_instruction(in) << "\n";
    } catch (const std::exception& e) {
        out_ << "cannot decode pc " << pc << ": " << e.what() << "\n";
    }
}

bool debugger::step_one() {
    if (!vm_.step_once()) {
        out_ << "program finished\n";
        return false;
    }
    print_location();
    return true;
}

bool debugger::do_continue() {
    // when the user continues from a breakpoint at the current instruction we
    // must step over it once, otherwise continue would stop immediately.
    bool first = true;
    while (!vm_.finished()) {
        if (!first && should_stop()) {
            print_location();
            return true;
        }
        first = false;
        if (!vm_.step_once()) {
            break;
        }
        if (should_stop()) {
            print_location();
            return true;
        }
    }
    out_ << "program finished\n";
    return false;
}

void debugger::print_frames() {
    const auto& frames = vm_.frames();
    if (frames.empty()) {
        out_ << "no frames\n";
        return;
    }
    for (std::size_t i = frames.size(); i-- > 0;) {
        const auto& f = frames[i];
        const function_info* info = f.function < vm_.code().functions.size()
                                         ? &vm_.code().functions[f.function]
                                         : nullptr;
        out_ << "#" << i << " " << (info != nullptr ? info->name : std::string("?"))
             << " base=" << f.base << " return=" << f.return_pc << "\n";
    }
    out_ << "pc=" << vm_.pc() << "\n";
}

void debugger::print_stack() {
    std::size_t sp = vm_.sp();
    const value* stack = vm_.stack();
    if (sp == 0) {
        out_ << "stack empty\n";
        return;
    }
    std::size_t first = sp > 16 ? sp - 16 : 0;
    for (std::size_t i = first; i < sp; ++i) {
        out_ << (i == sp - 1 ? " -> " : "    ") << i << " = "
             << format_value(stack[i], vm_.gc_heap(), vm_.pc()) << "\n";
    }
}

void debugger::print_locals() {
    if (vm_.frames().empty()) {
        out_ << "no frame\n";
        return;
    }
    const auto& frame = vm_.frames().back();
    const function_info* info = frame.function < vm_.code().functions.size()
                                      ? &vm_.code().functions[frame.function]
                                      : nullptr;
    if (info == nullptr) {
        out_ << "no function info\n";
        return;
    }
    const value* stack = vm_.stack();
    for (std::uint16_t i = 0; i < info->slots; ++i) {
        out_ << "slot " << i << " = "
             << format_value(stack[frame.base + i], vm_.gc_heap(), vm_.pc())
             << "\n";
    }
}

void debugger::print_globals() {
    const auto& globals = vm_.globals();
    if (globals.empty()) {
        out_ << "no globals\n";
        return;
    }
    for (std::size_t i = 0; i < globals.size(); ++i) {
        out_ << "global " << i << " = "
             << format_value(globals[i], vm_.gc_heap(), vm_.pc()) << "\n";
    }
}

void debugger::print_expression(const std::string& text) {
    std::string expr = trim_copy(text);
    if (expr.empty()) {
        out_ << "usage: print <$pc|$sp|local N|global N|stack N|result|number>\n";
        return;
    }
    std::istringstream s(expr);
    std::string first;
    s >> first;
    if (first == "$pc") {
        out_ << "= " << vm_.pc() << "\n";
        return;
    }
    if (first == "$sp") {
        out_ << "= " << vm_.sp() << "\n";
        return;
    }
    if (first == "result") {
        out_ << "= " << format_value(vm_.result(), vm_.gc_heap(), vm_.pc()) << "\n";
        return;
    }
    std::uint32_t index = 0;
    if (first == "local" || first == "global" || first == "stack") {
        std::string arg;
        if (!(s >> arg) || !parse_u32(arg, index)) {
            out_ << "expected an index\n";
            return;
        }
        if (first == "local") {
            if (vm_.frames().empty()) {
                out_ << "no frame\n";
                return;
            }
            const auto& frame = vm_.frames().back();
            out_ << "= "
                 << format_value(vm_.stack()[frame.base + index], vm_.gc_heap(),
                                 vm_.pc())
                 << "\n";
            return;
        }
        if (first == "global") {
            if (index >= vm_.globals().size()) {
                out_ << "global out of range\n";
                return;
            }
            out_ << "= "
                 << format_value(vm_.globals()[index], vm_.gc_heap(), vm_.pc())
                 << "\n";
            return;
        }
        std::size_t sp = vm_.sp();
        if (index >= sp) {
            out_ << "stack index out of range\n";
            return;
        }
        out_ << "= "
             << format_value(vm_.stack()[sp - 1 - index], vm_.gc_heap(), vm_.pc())
             << "\n";
        return;
    }
    if (parse_u32(first, index)) {
        out_ << "= " << index << "\n";
        return;
    }
    out_ << "unknown expression: " << expr << "\n";
}

void debugger::print_disassembly() {
    if (vm_.finished()) {
        out_ << "program finished\n";
        return;
    }
    std::uint32_t pc = vm_.pc();
    const auto& code = vm_.code().code;
    for (int i = 0; i < 6 && pc < code.size(); ++i) {
        try {
            instruction in = decode(code.data(), code.size(), pc);
            out_ << render_instruction(in) << "\n";
            if (in.size == 0) {
                break;
            }
            pc += in.size;
        } catch (const std::exception& e) {
            out_ << "cannot decode pc " << pc << ": " << e.what() << "\n";
            break;
        }
    }
}

// here be dragons
void debugger::print_help() {
    out_ << "commands:\n"
         << "  help                 show this text\n"
         << "  step [n]             execute n instructions (default 1)\n"
         << "  continue             run until a breakpoint or the end\n"
         << "  break <pc>           add a breakpoint\n"
         << "  delete <pc>          remove a breakpoint\n"
         << "  info break           list breakpoints\n"
         << "  watch load|store|value <pc>\n"
         << "  info watch           list watchpoints\n"
         << "  bt                   show call frames\n"
         << "  stack                show the top of the value stack\n"
         << "  locals               show the current frame slots\n"
         << "  globals              show global slots\n"
         << "  print <expr>         $pc, $sp, local N, global N, stack N, result\n"
         << "  disasm               disassemble from the current pc\n"
         << "  gc                   collect garbage now\n"
         << "  quit                 leave the debugger\n";
}

bool debugger::execute(const std::string& line) {
    std::string text = trim_copy(line);
    if (text.empty()) {
        return true;
    }
    std::istringstream s(text);
    std::string cmd;
    s >> cmd;

    if (cmd == "q" || cmd == "quit" || cmd == "exit") {
        quit_ = true;
        return false;
    }
    if (cmd == "h" || cmd == "help") {
        print_help();
        return true;
    }
    if (cmd == "s" || cmd == "step") {
        int n = 1;
        if (!(s >> n) || n < 1) {
            n = 1;
        }
        for (int i = 0; i < n; ++i) {
            if (!step_one()) {
                break;
            }
        }
        return true;
    }
    if (cmd == "c" || cmd == "continue" || cmd == "run") {
        do_continue();
        return true;
    }
    if (cmd == "b" || cmd == "break") {
        std::string arg;
        std::uint32_t pc = 0;
        if (!(s >> arg) || !parse_u32(arg, pc)) {
            out_ << "usage: break <pc>\n";
        } else if (!breaks_.add(pc)) {
            out_ << "breakpoint already set at " << pc << "\n";
        } else {
            out_ << "breakpoint set at " << pc << "\n";
        }
        return true;
    }
    if (cmd == "d" || cmd == "delete") {
        std::string arg;
        std::uint32_t pc = 0;
        if (!(s >> arg) || !parse_u32(arg, pc)) {
            out_ << "usage: delete <pc>\n";
        } else if (!breaks_.remove(pc)) {
            out_ << "no breakpoint at " << pc << "\n";
        } else {
            out_ << "breakpoint removed at " << pc << "\n";
        }
        return true;
    }
    if (cmd == "info") {
        std::string what;
        s >> what;
        if (what == "break" || what == "breakpoints" || what == "b") {
            for (const auto& b : breaks_.dump()) {
                out_ << "break " << b.pc << (b.enabled ? "" : " (disabled)") << "\n";
            }
            if (breaks_.empty()) {
                out_ << "no breakpoints\n";
            }
        } else if (what == "watch" || what == "watchpoints" || what == "w") {
            for (const auto& w : watches_.dump()) {
                const char* kind = w.type == watch_type::load ? "load"
                                   : w.type == watch_type::store ? "store"
                                                                 : "value";
                out_ << "watch " << kind << " " << w.pc << "\n";
            }
            if (watches_.count() == 0) {
                out_ << "no watchpoints\n";
            }
        } else {
            out_ << "usage: info break|watch\n";
        }
        return true;
    }
    if (cmd == "w" || cmd == "watch") {
        std::string kind;
        std::string arg;
        std::uint32_t pc = 0;
        if (!(s >> kind) || !(s >> arg) || !parse_u32(arg, pc)) {
            out_ << "usage: watch load|store|value <pc>\n";
            return true;
        }
        if (kind == "load") {
            watches_.watch_load(pc);
        } else if (kind == "store") {
            watches_.watch_store(pc);
        } else if (kind == "value") {
            watches_.watch_value(pc);
        } else {
            out_ << "unknown watch kind: " << kind << "\n";
            return true;
        }
        out_ << "watchpoint set at " << pc << "\n";
        return true;
    }
    if (cmd == "bt" || cmd == "where") {
        print_frames();
        return true;
    }
    if (cmd == "stack") {
        print_stack();
        return true;
    }
    if (cmd == "locals") {
        print_locals();
        return true;
    }
    if (cmd == "globals") {
        print_globals();
        return true;
    }
    if (cmd == "p" || cmd == "print") {
        std::string rest;
        std::getline(s, rest);
        print_expression(rest);
        return true;
    }
    if (cmd == "dis" || cmd == "disasm" || cmd == "disassemble") {
        print_disassembly();
        return true;
    }
    if (cmd == "gc") {
        vm_.collect_gc();
        out_ << "gc done\n";
        return true;
    }
    out_ << "unknown command: " << cmd << " (try help)\n";
    return true;
}

int debugger::run() {
    out_ << "virex debugger, type help for commands\n";
    vm_.start();
    print_location();
    std::string line;
    while (!quit_) {
        if (echo_) {
            out_ << "(virex) " << std::flush;
        }
        if (!std::getline(in_, line)) {
            break;
        }
        if (echo_) {
            out_ << line << "\n";
        }
        execute(line);
        if (vm_.finished() && !quit_) {
            out_ << "program finished\n";
            break;
        }
    }
    return 0;
}

} // namespace virex
// nothing to see here
// somehow this works
