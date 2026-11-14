#include "test_harness.h"

#include "bytecode/assembler.h"
#include "bytecode/verifier.h"
#include "common/error.h"
#include "gc/heap/heap.h"
#include "interpreter/vm.h"
#include "module/encoder.h"

#include <algorithm>
#include <string>

namespace {

virex::program assemble_text(const std::string& source) {
    return virex::assemble(source, "patch_test");
}

std::int64_t run(const virex::program& source) {
    virex::program p = source;
    virex::heap h(1 << 20);
    virex::vm_options o;
    o.jit = false;
    o.gc_threshold = 1024;
    virex::vm m(p, h, o);
    return virex::int_of(m.run());
}

bool contains(const std::string& text, const std::string& needle) {
    return text.find(needle) != std::string::npos;
}

} // namespace

void test_patch() {
    using namespace virex;

    const std::string target =
        ".name \"t\"\n"
        ".globals 1\n"
        ".function main 0 1\n"
        "  push 5\n"
        "  store_global 0\n"
        "  push 4\n"
        "  call double 1\n"
        "  ret\n"
        ".function double 1 0\n"
        "  load_local 0\n"
        "  push 2\n"
        "  mul\n"
        "  ret\n";

    program base = assemble_text(target);
    verify(base, 65536);
    require_eq(run(base), 8, "target doubles on its own");

    // the replacement body lands after the target, and the call site keeps its
    // function index, so the old caller finds the new code without a fixup
    program scaled = assemble_patch(
        ".function double 1 0\n"
        "  load_local 0\n"
        "  push 10\n"
        "  mul\n"
        "  ret\n",
        base);
    require_eq(run(scaled), 40, "patched body is called from the target");
    require(scaled.functions.size() == base.functions.size(),
            "overriding does not add a function");
    require(scaled.functions[1].name == "double", "the slot keeps its name");
    require(scaled.functions[1].entry >= base.code.size(),
            "the new body starts after the target's bytes");
    require(scaled.code.size() > base.code.size(), "dead code is left alone");
    require(std::equal(base.code.begin(), base.code.end(), scaled.code.begin()),
            "the target prefix survives byte for byte");

    // a patch may bring its own helper and its own labels; branch targets are
    // still local to the patch source, not to the final layout
    program extended = assemble_patch(
        ".function main 0 1\n"
        "  push 1\n"
        "  jz zero\n"
        "  push 9\n"
        "  call triple 1\n"
        "  ret\n"
        "zero:\n"
        "  push 7\n"
        "  ret\n"
        ".function triple 1 0\n"
        "  load_local 0\n"
        "  push 3\n"
        "  mul\n"
        "  ret\n",
        base);
    require_eq(run(extended), 27, "new function and local labels work");
    require(extended.functions.size() == base.functions.size() + 1,
            "a new function is appended");
    require(extended.functions.back().name == "triple", "the new name is kept");

    // the entry function can be replaced too, which is the bluntest patch and
    // therefore the one most likely to be used
    program entry = assemble_patch(
        ".function main 0 1\n"
        "  push 1\n"
        "  jz zero\n"
        "  push 21\n"
        "  ret\n"
        "zero:\n"
        "  push 0\n"
        "  ret\n",
        base);
    require_eq(run(entry), 21, "the entry function can be replaced");

    // a patch can grow the global table but never shrink it
    program globals = assemble_patch(
        ".globals 3\n"
        ".function main 0 1\n"
        "  push 77\n"
        "  store_global 2\n"
        "  load_global 2\n"
        "  ret\n",
        base);
    require_eq(run(globals), 77, "new globals are usable");
    require_eq(static_cast<std::int64_t>(globals.global_count), 3,
               "the global table grows");

    // method bindings are stored by id in the target, so a patch that only
    // replaces the body must not clear them
    program record = assemble_text(
        ".name \"r\"\n"
        ".globals 0\n"
        ".struct \"Point\" 1 \"x\"\n"
        ".method \"Point\" \"get\" Point__get\n"
        ".function main 0 1\n"
        "  push 5\n"
        "  new_struct \"Point\" 1\n"
        "  store_local 0\n"
        "  load_local 0\n"
        "  call_method \"get\" 0\n"
        "  ret\n"
        ".function Point__get 1 0\n"
        "  load_local 0\n"
        "  load_field \"x\"\n"
        "  ret\n");
    verify(record, 65536);
    require_eq(run(record), 5, "method dispatch works before the patch");

    program rebound = assemble_patch(
        ".function Point__get 1 0\n"
        "  load_local 0\n"
        "  load_field \"x\"\n"
        "  push 1\n"
        "  add\n"
        "  ret\n",
        record);
    require_eq(run(rebound), 6, "the method binding still points at the body");
    require(rebound.structs.size() == record.structs.size(),
            "patching adds no struct");

    // a patch may declare a new struct and its method, and the members table
    // has to stay aligned with the old struct indexes
    program pair = assemble_patch(
        ".struct \"Pair\" 2 \"a\" \"b\"\n"
        ".method \"Pair\" \"sum\" Pair__sum\n"
        ".function main 0 1\n"
        "  push 3\n"
        "  push 4\n"
        "  new_struct \"Pair\" 2\n"
        "  store_local 0\n"
        "  load_local 0\n"
        "  call_method \"sum\" 0\n"
        "  ret\n"
        ".function Pair__sum 1 0\n"
        "  load_local 0\n"
        "  load_field \"a\"\n"
        "  load_local 0\n"
        "  load_field \"b\"\n"
        "  add\n"
        "  ret\n",
        record);
    require_eq(run(pair), 7, "a patch can add a struct with a method");
    require(pair.structs.size() == record.structs.size() + 1,
            "the new struct is appended");
    require(pair.members.size() == record.members.size() + 3,
            "new members are appended");

    // the canonical artifact claim has to survive a patch as well
    program round = vxc_to_program(program_to_vxc(pair));
    require_eq(run(round), 7, "a patched module roundtrips");

    // a patch can name the file its new lines belong to, and the target keeps
    // its own table instead of being rewritten by the patch
    program located = assemble_text(
        ".name \"located\"\n"
        ".file \"target.vx\"\n"
        ".function main 0 0\n"
        ".line 2\n"
        "  push 1\n"
        "  ret\n");
    program relocated = assemble_patch(
        ".file \"fixes.vx\"\n"
        ".function main 0 0\n"
        ".line 9\n"
        "  push 2\n"
        "  ret\n",
        located);
    require_eq(static_cast<std::int64_t>(relocated.files.size()), 2,
               "the patch adds a file");
    require_str(relocated.files[0], "target.vx", "target file survives");
    require_str(relocated.files[1], "fixes.vx", "patch file is appended");
    require_eq(relocated.lines.back().file, 1, "new line points at the patch");
    require_eq(relocated.lines.back().line, 9, "new line keeps its number");
    require_eq(run(relocated), 2, "the relocated patch runs");

    // a patch that names the same function twice is a mistake, not a merge
    bool duplicate = false;
    try {
        assemble_patch(
            ".function double 1 0\n  push 1\n  ret\n"
            ".function double 1 0\n  push 2\n  ret\n",
            base);
    } catch (const asm_error& e) {
        duplicate = contains(e.what(), "duplicate function");
    }
    require(duplicate, "a patch cannot define one function twice");

    // and a patch that leaves the stack broken gets caught by the verifier
    // before anything runs
    bool broken = false;
    try {
        program bad = assemble_patch(
            ".function double 1 0\n  pop\n  push 1\n  ret\n", base);
        verify(bad, 65536);
    } catch (const verify_error&) {
        broken = true;
    }
    require(broken, "the verifier runs on the patched program");

    // a function name and a label in the same patch cannot collide
    bool clash = false;
    try {
        assemble_patch(
            ".function helper 1 0\n"
            "  load_local 0\n"
            "  ret\n"
            "helper:\n"
            "  push 1\n"
            "  ret\n",
            base);
    } catch (const asm_error& e) {
        clash = contains(e.what(), "duplicate label");
    }
    require(clash, "a patch label cannot shadow a patched function");

    bool reverse_clash = false;
    try {
        assemble_patch(
            ".function first 1 0\n"
            "  load_local 0\n"
            "  ret\n"
            "helper:\n"
            ".function helper 1 0\n"
            "  load_local 0\n"
            "  ret\n",
            base);
    } catch (const asm_error& e) {
        reverse_clash = contains(e.what(), "function clashes with label");
    }
    require(reverse_clash, "a function cannot shadow an earlier label");
}
