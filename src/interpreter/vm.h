#pragma once

#include "bytecode/program.h"
#include "gc/heap/heap.h"
#include "interpreter/exceptions/handler_stack.h"
#include "interpreter/jit_state.h"
#include "interpreter/profiler.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <ostream>
#include <vector>

namespace virex {

struct vm_error;
class task_runtime;

class vm_options {
public:
    std::size_t stack_limit = 65536;
    std::size_t gc_threshold = 64 * 1024;
    std::uint64_t hot_threshold = 32;
    bool jit = true;
    bool trace = false;
    bool gc_stress = false;
    // instruction budget, 0 means no limit. when set, execution stays
    // interpreted so the count is exact rather than a jit estimate
    std::uint64_t fuel = 0;
    std::ostream* out = nullptr;
    std::vector<std::string> program_args;
    // tasks share the parent's runtime, heap and globals. a root vm creates
    // the runtime itself, so these stay empty for the entry machine.
    task_runtime* runtime = nullptr;
    std::shared_ptr<std::vector<value>> globals;
    // interpreted instructions between cooperative switches. zero keeps the
    // task running until it calls a blocking native, which is what the entry
    // machine wants.
    std::size_t yield_interval = 0;
    // spawned tasks keep a modest stack. the entry task keeps a larger one so
    // deeply recursive natives behave as they did on the process stack.
    std::size_t task_stack_bytes = 256 * 1024;
    std::size_t root_stack_bytes = 2 * 1024 * 1024;
    // disable process_run/process_shell natives for sandboxed execution.
    bool allow_process = true;
    // capability gates for sandboxed runs. defaults keep existing behavior.
    bool allow_fs_read = true;
    bool allow_fs_write = true;
    bool allow_net = true;
    bool allow_env = true;
};

struct frame_info {
    std::uint32_t function = 0;
    std::uint32_t base = 0;
    std::uint32_t return_pc = 0;
};

struct run_stats {
    std::uint64_t interpreted_ops = 0;
    std::uint64_t jit_blocks = 0;
    std::uint64_t gc_collections = 0;
};

class jit_engine;

class vm {
public:
    vm(program& p, heap& h, vm_options options = {});
    ~vm();

    vm(const vm&) = delete;
    vm& operator=(const vm&) = delete;

    value run();
    // runs the frame that start or start_function installed to completion.
    // a task fiber calls this directly because start has already happened.
    value execute();
    void reset();
    // initialize the entry frame without running, used by the debugger
    void start();
    // install a frame for a function value and the supplied arguments. used
    // by task_spawn; the callee may be a plain function or a closure with a
    // hidden slot zero.
    void start_function(value callable, const std::vector<value>& args);
    // execute exactly one bytecode instruction, returns false when the vm stops
    bool step_once();
    void collect_gc();

    program& code() { return program_; }
    const program& code() const { return program_; }
    heap& gc_heap() { return heap_; }
    const run_stats& stats() const { return stats_; }
    profiler& profile() { return profiler_; }
    std::vector<value>& globals() { return *globals_; }
    const std::vector<value>& globals() const { return *globals_; }
    const std::shared_ptr<std::vector<value>>& shared_globals() const {
        return globals_;
    }
    task_runtime* runtime() { return runtime_; }
    const vm_options& options() const { return options_; }
    std::vector<frame_info>& frames() { return frames_; }
    const std::vector<frame_info>& frames() const { return frames_; }
    jit_engine* jit() { return jit_.get(); }

    std::uint32_t pc() const { return pc_; }
    std::size_t sp() const { return state.sp; }
    const value* stack() const { return state.stack; }
    bool finished() const { return !running_ || frames_.empty(); }
    const value& result() const { return result_; }
    bool exit_requested() const { return exit_requested_; }
    int exit_code() const { return exit_code_; }

private:
    void step();
    // runs one instruction and turns a caught runtime error into a language
    // error object before control leaves the machine
    void step_checked();
    void dispatch_error(const vm_error& e, const char* source);
    void push(value v);
    value pop();
    value peek() const;
    void call_function(std::uint16_t fn, std::uint16_t argc, std::uint32_t ret_pc);
    void do_return();
    void throw_value(value ex, std::uint32_t where);
    void maybe_collect();
    value with_gc(const std::function<value()>& work);
    void with_gc_void(const std::function<void()>& work);
    value alloc_string(const std::uint8_t* data, std::uint32_t len);
    value alloc_list(std::uint32_t count);
    value alloc_list_raw(std::uint32_t count);
    value alloc_map();

    program& program_;
    heap& heap_;
    vm_options options_;
    std::ostream* out_;
    std::vector<value> stack_data_;
    std::shared_ptr<std::vector<value>> globals_;
    std::vector<frame_info> frames_;
    handler_stack handlers_;

    profiler profiler_;
    std::unique_ptr<jit_engine> jit_;
    // the entry machine owns the runtime; task machines only borrow it
    std::unique_ptr<task_runtime> runtime_storage_;
    task_runtime* runtime_ = nullptr;
    bool owns_globals_ = false;
    std::size_t yield_counter_ = 0;
    run_stats stats_;
    std::size_t next_gc_ = 0;
    std::uint32_t pc_ = 0;
    bool running_ = false;
    value result_ = null_value;
    bool exit_requested_ = false;
    int exit_code_ = 0;

    jit_state state;  // JIT state for generated code
};

} // namespace virex
