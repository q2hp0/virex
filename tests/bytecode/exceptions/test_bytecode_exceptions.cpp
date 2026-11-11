#include "test_harness.h"

#include "bytecode/assembler.h"
#include "bytecode/disassembler.h"
#include "bytecode/verifier.h"
#include "common/error.h"
#include "gc/heap/heap.h"
#include "interpreter/vm.h"

#include <string>

namespace {

// abandon all hope
std::int64_t run_int(const std::string& src, bool jit = false,
                     std::size_t heap_bytes = 1 << 20) {
    virex::program p = virex::assemble(src, "exctest");
    virex::heap h(heap_bytes);
    virex::vm_options o;
    o.jit = jit;
    o.hot_threshold = 2;
    o.gc_threshold = 1024;
    virex::vm m(p, h, o);
    return virex::int_of(m.run());
}

bool verify_fails(const std::string& src) {
    try {
        virex::program p = virex::assemble(src, "exctest");
        virex::verify(p, 65536);
    } catch (const virex::verify_error&) {
        return true;
    }
    return false;
}

}

// oops
void test_bytecode_exceptions() {
    using namespace virex;

    require_eq(run_int(
        ".function main 0 1\n"
        "  try_begin handler\n"
        "  push 7\n"
        "  throw\n"
        "handler:\n"
        "  store_local 0\n"
        "  load_local 0\n"
        "  ret\n"), 7, "bytecode catch receives the value");

    // a try that completes normally pops its handler and keeps going
    require_eq(run_int(
        ".function main 0 1\n"
        "  try_begin handler\n"
        "  push 1\n"
        "  store_local 0\n"
        "  try_end\n"
        "  load_local 0\n"
        "  push 2\n"
        "  add\n"
        "  ret\n"
        "handler:\n"
        "  push 99\n"
        "  ret\n"), 3, "normal try path");

    // unwinding drops callee frames and restores the caller stack
    require_eq(run_int(
        ".function main 0 1\n"
        "  try_begin handler\n"
        "  call boom 0\n"
        "  pop\n"
        "  push 1\n"
        "  ret\n"
        "handler:\n"
        "  store_local 0\n"
        "  load_local 0\n"
        "  ret\n"
        ".function boom 0 0\n"
        "  push 42\n"
        "  throw\n"), 42, "throw unwinds a callee frame");

    // a throw inside a catch is caught by the enclosing try
    require_eq(run_int(
        ".function main 0 1\n"
        "  try_begin outer\n"
        "  try_begin inner\n"
        "  push 1\n"
        "  throw\n"
        "inner:\n"
        "  push 2\n"
        "  throw\n"
        "outer:\n"
        "  store_local 0\n"
        "  load_local 0\n"
        "  ret\n"), 2, "catch can rethrow to an outer handler");

    // returning from inside a try removes its handler, so a later throw in the
    // caller is not captured by the dead frame
    require_eq(run_int(
        ".function main 0 1\n"
        "  push 0\n"
        "  call inner 0\n"
        "  pop\n"
        "  try_begin handler\n"
        "  push 8\n"
        "  throw\n"
        "handler:\n"
        "  store_local 0\n"
        "  load_local 0\n"
        "  ret\n"
        ".function inner 0 0\n"
        "  try_begin unreachable\n"
        "  push 5\n"
        "  ret\n"
        "unreachable:\n"
        "  push 9\n"
        "  ret\n"), 8, "return cleans handlers owned by the frame");

    // the exception value sits on the operand stack after dispatch, so a
    // catch that does not bind it still has to pop it
    require_eq(run_int(
        ".function main 0 0\n"
        "  try_begin handler\n"
        "  push 3\n"
        "  throw\n"
        "handler:\n"
        "  pop\n"
        "  push 11\n"
        "  ret\n"), 11, "bare catch pops the value");

    // hot loops that contain try blocks still run correctly with the jit on
    require_eq(run_int(
        ".function main 0 2\n"
        "  push 0\n"
        "  store_local 0\n"
        "  push 0\n"
        "  store_local 1\n"
        "loop:\n"
        "  load_local 1\n"
        "  push 200\n"
        "  lt\n"
        "  jz done\n"
        "  try_begin handler\n"
        "  load_local 1\n"
        "  push 50\n"
        "  mod\n"
        "  jz skip\n"
        "  load_local 1\n"
        "  throw\n"
        "skip:\n"
        "  try_end\n"
        "  jmp step\n"
        "handler:\n"
        "  pop\n"
        "step:\n"
        "  load_local 1\n"
        "  push 1\n"
        "  add\n"
        "  store_local 1\n"
        "  jmp loop\n"
        "done:\n"
        "  load_local 1\n"
        "  ret\n", true), 200, "jit falls back to the interpreter for try");

    require(verify_fails(
        ".function main 0 0\n"
        "  try_begin outside\n"
        "  push 1\n"
        "  ret\n"
        ".function helper 0 0\n"
        "outside:\n"
        "  push_null\n"
        "  ret\n"), "try target leaves the function");

    // the disassembler renders the try target
    program p = assemble(
        ".function main 0 0\n"
        "  try_begin handler\n"
        "  push_null\n"
        "  ret\n"
        "handler:\n"
        "  push_null\n"
        "  ret\n", "disasm");
    std::string text = disassemble(p);
    require(text.find("try_begin") != std::string::npos, "try_begin disassembles");
    require(text.find("try_end") == std::string::npos, "no phantom try_end");

    // an uncaught value becomes a vm error that names the value
    program u = assemble(
        ".function main 0 0\n"
        "  push 7\n"
        "  throw\n", "uncaught");
    heap h(1 << 20);
    vm_options o;
    o.jit = false;
    vm m(u, h, o);
    bool raised = false;
    try {
        m.run();
    } catch (const vm_error& e) {
        raised = true;
        require(std::string(e.what()).find("uncaught exception") !=
                    std::string::npos,
                "uncaught message");
        require(std::string(e.what()).find("7") != std::string::npos,
                "uncaught value appears");
    }
    require(raised, "uncaught throw raises vm_error");
    require(h.validate(), "heap validates after exception");
}
// leaving this for future me
// fixed it by vibes
