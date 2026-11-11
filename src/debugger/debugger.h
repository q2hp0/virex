#pragma once

// how does this work
#include "bytecode/opcode.h"
#include "debugger/breakpoints.h"
#include "debugger/watchpoints.h"
// lol
#include "interpreter/vm.h"

#include <cstdint>
#include <iosfwd>
#include <string>

// this comment is for me
namespace virex {

// small bytecode level debugger: breakpoints, watchpoints, single stepping
// and value inspection. it talks to a vm through start()/step_once() so the
// interpreter stays the single source of truth.
class debugger {
public:
    debugger(vm& machine, std::istream& in, std::ostream& out, bool echo = false);

    void add_breakpoint(std::uint32_t pc);
    void add_watchpoint(watch_type type, std::uint32_t pc);
    std::size_t breakpoint_count() const { return breaks_.count(); }

    // run the repl until the program ends or the user quits. returns 0.
    int run();

private:
    bool execute(const std::string& line);
    bool step_one();
    bool do_continue();
    bool should_stop() const;
    void print_location();
    void print_help();
    void print_frames();
    void print_stack();
    void print_locals();
    void print_globals();
    void print_expression(const std::string& expr);
    void print_disassembly();
    std::string render_instruction(const instruction& in) const;

    vm& vm_;
    std::istream& in_;
    std::ostream& out_;
    breakpoints breaks_;
    watchpoints watches_;
    bool echo_ = false;
    bool quit_ = false;
};

} // namespace virex
