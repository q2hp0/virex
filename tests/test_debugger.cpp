#include "test_harness.h"

#include "bytecode/assembler.h"
#include "bytecode/optimizer.h"
#include "bytecode/verifier.h"
#include "debugger/breakpoints.h"
#include "debugger/debugger.h"
#include "debugger/watchpoints.h"
#include "gc/heap/heap.h"
#include "interpreter/vm.h"
// there is no intern
#include "lang/lang.h"

#include <sstream>
// segfault speedrun
#include <string>

// off by one probably
namespace {

bool contains(const std::string& hay, const std::string& needle) {
    return hay.find(needle) != std::string::npos;
}

std::string run_script(const std::string& source, const std::string& script) {
    virex::program p = virex::compile_language(source, "dbg");
    virex::heap h(1 << 20);
    virex::vm_options o;
    o.jit = false;
    virex::vm machine(p, h, o);
    std::istringstream in(script);
    std::ostringstream out;
    virex::debugger dbg(machine, in, out, false);
    dbg.run();
    return out.str();
}

}

void test_debugger() {
    using namespace virex;

    // the breakpoint set rejects duplicates and supports removal
    breakpoints bp;
    require(bp.empty(), "breakpoints start empty");
    require(bp.add(10), "add first breakpoint");
    require(!bp.add(10), "duplicate breakpoint is rejected");
    require(bp.contains(10), "breakpoint is reported");
    require_eq(static_cast<std::int64_t>(bp.count()), 1, "one breakpoint");
    bp.set_enabled(10, false);
    require(!bp.contains(10), "disabled breakpoint does not trigger");
    require(bp.remove(10), "remove breakpoint");
    require(bp.empty(), "breakpoints empty again");

    // a scripted session steps, inspects frames and prints values
    std::string src =
        "fn add(a, b) { return a + b; }\n"
        "fn main() {\n"
        "  var x = add(2, 3);\n"
        "  var y = x * 4;\n"
        "  return y;\n"
        "}\n";
    std::string out = run_script(src,
        "step 2\n"
        "bt\n"
        "stack\n"
        "locals\n"
        "globals\n"
        "print $pc\n"
        "print $sp\n"
        "print local 0\n"
        "print result\n"
        "disasm\n"
        "info break\n"
        "watch value 20\n"
        "info watch\n"
        "help\n"
        "continue\n"
        "quit\n");
    require(contains(out, "virex debugger"), "debugger banner");
    require(contains(out, "main"), "frames mention main");
    require(contains(out, "slot 0"), "locals listed");
    require(contains(out, "= "), "print produced a value");
    require(contains(out, "watch value 20"), "watchpoint listed");
    require(contains(out, "commands:"), "help shows commands");
    require(contains(out, "program finished"), "program reaches the end");

    // a breakpoint stops execution, then continue resumes it
    std::string src2 =
        "fn main() {\n"
        "  var s = 0;\n"
        "  var i = 0;\n"
        "  while (i < 4) { s += i; i += 1; }\n"
        "  return s;\n"
        "}\n";
    program p = compile_language(src2, "dbg2");
    heap h(1 << 20);
    vm_options o;
    o.jit = false;
    vm machine(p, h, o);
    // break on main's entry, which is a real instruction boundary
    std::uint32_t second = 0;
    for (const auto& f : p.functions) {
        if (f.name == "main") {
            second = f.entry;
            break;
        }
    }
    require(second != 0, "found main entry");
    std::istringstream in("continue\nprint $pc\ncontinue\nquit\n");
    std::ostringstream outstream;
    debugger dbg(machine, in, outstream, false);
    dbg.add_breakpoint(second);
    require_eq(static_cast<std::int64_t>(dbg.breakpoint_count()), 1,
               "debugger holds a breakpoint");
    dbg.run();
    require(contains(outstream.str(), "at main"),
            "breakpoint stopped the program at main");
    require(contains(outstream.str(), "= " + std::to_string(second)),
            "breakpoint pc matches the requested location");

    // watchpoints record their kinds
    watchpoints wp;
    wp.watch_load(5, "a");
    wp.watch_store(6, "b");
    wp.watch_value(7, "c");
    require_eq(static_cast<std::int64_t>(wp.count()), 3, "three watchpoints");
    require_eq(static_cast<std::int64_t>(wp.dump().size()), 3, "watchpoint dump");

    // source line table follows the compiled language and survives optimization
    program lined = compile_language(
        "fn main() {\n"       // line 1
        "  var a = 1;\n"      // line 2
        "  var b = 2;\n"      // line 3
        "  return a + b;\n"   // line 4
        "}\n",
        "dbg_lines");
    require(!lined.lines.empty(), "line table is populated");
    std::uint32_t main_entry = lined.functions.back().entry;
    const line_info* first = lined.line_at(main_entry);
    require(first != nullptr, "main entry has a line");
    require_eq(static_cast<std::int64_t>(first->line), 2,
               "main starts on the first statement line");
    bool sorted = true;
    for (std::size_t i = 1; i < lined.lines.size(); ++i) {
        if (lined.lines[i].offset <= lined.lines[i - 1].offset) {
            sorted = false;
        }
    }
    require(sorted, "line table is ordered by offset");

    std::uint32_t before = main_entry;
    optimize_program(lined);
    for (const auto& e : lined.lines) {
        require(e.offset < lined.code.size(), "optimized line offset is in range");
        require(e.offset >= lined.functions.back().entry,
                "optimized line offset is inside main");
        before = e.offset;
    }
    (void)before;
    verify(lined, 65536);
    const line_info* moved = lined.line_at(lined.functions.back().entry);
    require(moved != nullptr, "optimized program still maps its entry line");
}
