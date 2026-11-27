#include "test_harness.h"

#include "bytecode/assembler.h"
#include "bytecode/diff.h"
#include "module/encoder.h"

namespace {

virex::program assemble_text(const std::string& source) {
    return virex::assemble(source, "diff_test");
}

bool contains(const std::string& text, const std::string& needle) {
    return text.find(needle) != std::string::npos;
}

} // namespace

void test_diff() {
    using namespace virex;

    const std::string base =
        ".name \"d\"\n"
        ".globals 0\n"
        ".function main 0 1\n"
        "  push 1\n"
        "  jz L\n"
        "  push 2\n"
        "L:\n"
        "  push 0\n"
        "  ret\n";

    program a = assemble_text(base);
    program b = assemble_text(base);
    diff_result same = diff_programs(a, b, "a", "b");
    require(same.identical, "a program matches itself");
    require(contains(same.text, "identical"), "identical diff says so");

    // the encoded roundtrip has to look identical too, otherwise canonical
    // artifacts and source builds would disagree about what changed
    program round = vxc_to_program(program_to_vxc(a));
    require(diff_programs(a, round, "a", "vxc").identical,
            "module roundtrip diffs as identical");

    program inserted = assemble_text(
        ".name \"d\"\n"
        ".globals 0\n"
        ".function main 0 1\n"
        "  push 1\n"
        "  jz L\n"
        "  push 9\n"
        "  pop\n"
        "  push 2\n"
        "L:\n"
        "  push 0\n"
        "  ret\n");
    diff_result changed = diff_programs(a, inserted, "a", "b");
    require(!changed.identical, "insertion is a change");
    require(contains(changed.text, "  + push 9"), "inserted instruction shows");
    require(contains(changed.text, "  + pop"), "second inserted instruction shows");
    // the jump kept its shape, only its target offset moved with the code
    require(!contains(changed.text, "  - jz"), "a moved jump is not a change");
    require(!contains(changed.text, "  + jz"), "a moved jump is not a change");

    // a change in the minimum arity is metadata too, so a diff must not call
    // two programs with different defaults identical
    const std::string defaulted =
        ".name \"d\"\n"
        ".globals 0\n"
        ".function main 0 0\n"
        "  call greet 0\n"
        "  ret\n"
        ".function greet 1 0 0\n"
        "  push_null\n"
        "  ret\n";
    program with_default = assemble_text(defaulted);
    program without_default = assemble_text(
        ".name \"d\"\n"
        ".globals 0\n"
        ".function main 0 0\n"
        "  call greet 0\n"
        "  ret\n"
        ".function greet 1 0 1\n"
        "  push_null\n"
        "  ret\n");
    diff_result arity = diff_programs(with_default, without_default, "a", "b");
    require(!arity.identical, "minimum arity change is a change");
    require(contains(arity.text, "min_arity"), "minimum arity shows in the diff");

    program retargeted = assemble_text(
        ".name \"d\"\n"
        ".globals 0\n"
        ".function main 0 1\n"
        "  push 1\n"
        "  jnz L\n"
        "  push 2\n"
        "L:\n"
        "  push 0\n"
        "  ret\n");
    diff_result opcode = diff_programs(a, retargeted, "a", "b");
    require(!opcode.identical, "opcode change is a change");
    require(contains(opcode.text, "  - jz L0"), "old branch shows");
    require(contains(opcode.text, "  + jnz L0"), "new branch shows");

    program extra = assemble_text(
        ".name \"d\"\n"
        ".globals 0\n"
        ".function main 0 1\n"
        "  push 1\n"
        "  jz L\n"
        "  push 2\n"
        "L:\n"
        "  push 0\n"
        "  ret\n"
        ".function helper 1 0\n"
        "  load_local 0\n"
        "  ret\n");
    diff_result added = diff_programs(a, extra, "a", "b");
    require(!added.identical, "added function is a change");
    require(contains(added.text, "+ helper (added)"), "added function is named");

    diff_result removed = diff_programs(extra, a, "a", "b");
    require(!removed.identical, "removed function is a change");
    require(contains(removed.text, "- helper (removed)"),
            "removed function is named");

    program grown = assemble_text(
        ".name \"d\"\n"
        ".globals 0\n"
        ".function main 0 2\n"
        "  push 1\n"
        "  jz L\n"
        "  push 2\n"
        "L:\n"
        "  push 0\n"
        "  ret\n");
    diff_result meta = diff_programs(a, grown, "a", "b");
    require(!meta.identical, "local slot change is a change");
    require(contains(meta.text, "locals 1 -> 2"), "metadata change is reported");

    diff_result renamed = diff_programs(a, b, "before path", "after path");
    require(contains(renamed.text, "--- before path"), "before label is kept");
    require(contains(renamed.text, "+++ after path"), "after label is kept");
}
