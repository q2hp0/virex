#pragma once

#include "common/value.h"

#include <cstddef>
#include <ostream>
#include <string>
#include <vector>

namespace virex {

class heap;
struct program;
class task_runtime;

// natives are plain C++ functions behind one opcode. they keep the language
// surface out of the opcode table: adding a builtin is one table entry and one
// parser mapping, not a new instruction, verifier rule and jit bailout.
struct native_context {
    heap& h;
    std::size_t pc = 0;
    std::ostream* out = nullptr;
    const std::vector<std::string>* program_args = nullptr;
    bool exit_requested = false;
    int exit_code = 0;
    // set by the vm so natives that need record field names, such as json, can
    // read the type table without linking the interpreter into the stdlib
    const program* code = nullptr;
    // task and channel natives talk to the scheduler through this pointer.
    // it is null when a native runs outside a normal machine, as in a tool
    // that drives single instructions.
    task_runtime* runtime = nullptr;
    // process execution is powerful by design; sandboxed runs can disable it.
    bool allow_process = true;
    // capability gates for sandboxed runs. defaults keep existing behavior.
    bool allow_fs_read = true;
    bool allow_fs_write = true;
    bool allow_net = true;
    bool allow_env = true;
};

using native_fn = value (*)(native_context&, const value* args, std::size_t argc);

struct native_entry {
    const char* name;
    std::size_t arity;
    native_fn fn;
    // optional argument range. zero means "same as arity". arity stays the
    // count used when the native is turned into a first class value.
    std::size_t min_arity = 0;
    std::size_t max_arity = 0;
};

// true when argc is acceptable for this native. most natives accept exactly
// arity arguments; variadic ones set min_arity and max_arity.
bool native_accepts(const native_entry& entry, std::size_t argc);

std::size_t native_count();
const native_entry* native_by_id(std::size_t id);
const native_entry* native_by_name(const std::string& name);
// -1 when the name is not registered, used by the assembler to resolve
// call_native operands
int native_id(const std::string& name);
// re-resolve call_native slots from a loaded program's name table. old
// artifacts without the table are left alone. missing names get unbound stubs
// so the vm can report which binding is missing instead of failing verification.
bool relocate_native_slots(program& p);

// resolve a native id, registering an unbound stub if missing. this lets
// extern fn / generated bindings compile before the host registers them.
// calling an unbound stub at runtime throws a clear vm_error.
int native_ensure_registered(const std::string& name, std::size_t arity = 0,
                             std::size_t min_arity = 0, std::size_t max_arity = 255);
bool native_is_unbound_stub(native_fn fn);

// append extra native entries (for generated bindings/plugins).
// must be called before code that depends on stable native ids is cached.
void register_native_entries(std::vector<native_entry> entries);

} // namespace virex
