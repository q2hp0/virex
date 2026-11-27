#include "interpreter/vm.h"

#include "bytecode/opcode.h"
#include "bytecode/verifier.h"
#include "common/error.h"
#include "concurrency/task_runtime.h"
#include "errors/error_format.h"
#include "errors/error_object.h"
#include "errors/error_trace.h"
#include "jit/jit.h"
#include "stdlib/builtins.h"
#include "stdlib/native/native.h"
#include "stdlib/numeric/numeric.h"
#include "types/type_checker.h"

#include <algorithm>
#include <cstring>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>

namespace virex {

namespace {

std::int64_t want_int(value v, std::size_t pc, const char* what) {
    if (!is_int(v)) {
        throw vm_error(std::string(what) + " expects ints", pc, "type");
    }
    return int_of(v);
}

}

vm::vm(program& p, heap& h, vm_options options)
    : program_(p), heap_(h), options_(options), out_(options.out) {
    if (options_.stack_limit == 0) {
        throw std::runtime_error("stack limit must be positive");
    }
    if (out_ == nullptr) {
        out_ = &std::cout;
    }
    if (options_.fuel != 0) {
        // native blocks would run an unknown number of instructions off the
        // books, and a budget that cannot count is a suggestion
        options_.jit = false;
        if (options_.trace) {
            *out_ << "jit: off for a bounded run, every instruction has to be counted\n";
        }
    }
    // a loaded module may have been compiled against a different native
    // registration order. fix up call_native slots by name before the verifier
    // decides the ids are trustworthy.
    (void)relocate_native_slots(program_);
    heap_.bind_program(&program_);
    // check the bytecode before the vm starts trusting it. finding broken stack state halfway through is a terrible plan.
    // let the verifier be the annoying one up front.
    verify(program_, options_.stack_limit);
    profiler_.build(program_);
    jit_ = std::make_unique<jit_engine>(program_, profiler_.block_count());

    stack_data_.assign(options_.stack_limit, null_value);
    if (options_.globals) {
        // a task machine runs against the entry machine's globals, so module
        // state and every global assignment are shared across tasks.
        globals_ = options_.globals;
        owns_globals_ = false;
        if (globals_->size() < program_.global_count) {
            globals_->resize(program_.global_count, null_value);
        }
    } else {
        globals_ = std::make_shared<std::vector<value>>(program_.global_count,
                                                        null_value);
        owns_globals_ = true;
    }
    state.stack = stack_data_.data();
    state.sp = 0;
    state.frame_base = 0;
    state.globals = globals_->data();
    state.signal = 0;
    state.call_fn = 0;
    state.call_argc = 0;
    state.call_ret = 0;
    next_gc_ = std::max<std::size_t>(options_.gc_threshold, 1);

    // suspended tasks still hold live objects on their operand stacks, and a
    // channel may hold values between sends. every machine registers itself so
    // a collection started by one task keeps the others intact.
    heap_.add_root_marker(this, [this](heap& h) {
        h.mark_range(stack_data_.data(), state.sp);
        h.mark_range(globals_->data(), globals_->size());
        h.mark_value(result_);
    });

    if (options_.runtime == nullptr) {
        runtime_storage_ = std::make_unique<task_runtime>(*this);
        runtime_ = runtime_storage_.get();
    } else {
        runtime_ = options_.runtime;
    }
}

vm::~vm() {
    // task machines borrow the runtime, so only the entry machine destroys it.
    // doing this first leaves the heap without root markers for machines that
    // are already gone.
    runtime_storage_.reset();
    runtime_ = nullptr;
    heap_.remove_root_marker(this);
}

void vm::reset() {
    // reset wipes both stacks but leaves the heap and the compiled jit blocks exactly where they were
    std::fill(stack_data_.begin(), stack_data_.end(), null_value);
    if (owns_globals_) {
        std::fill(globals_->begin(), globals_->end(), null_value);
    }
    frames_.clear();
    handlers_.clear();
    state.sp = 0;
    state.frame_base = 0;
    pc_ = 0;
    running_ = false;
    result_ = null_value;
    stats_ = run_stats{};
    next_gc_ = std::max<std::size_t>(options_.gc_threshold, 1);
    exit_requested_ = false;
    exit_code_ = 0;
    yield_counter_ = 0;
    profiler_.reset_hits();
}

void vm::start() {
    reset();
    if (program_.functions.empty()) {
        throw fatal_error("no entry function", 0);
    }

    auto& main_fn = program_.functions.front();
    pc_ = main_fn.entry;
    // the entry frame is pushed by hand because no call instruction was around to create it
    frames_.push_back(frame_info{0, 0, 0});
    state.frame_base = 0;
    for (std::uint16_t i = 0; i < main_fn.slots; ++i) {
        push(null_value);
    }
    running_ = true;
}

bool vm::step_once() {
    if (!running_ || frames_.empty()) {
        return false;
    }
    step_checked();
    return running_ && !frames_.empty();
}

value vm::run() {
    start();
    // the entry machine runs as task zero. the runtime owns the scheduler so a
    // blocking native can suspend this frame and another task can use the cpu.
    if (runtime_storage_) {
        return runtime_storage_->run_root(*this);
    }
    return execute();
}

void vm::start_function(value callable, const std::vector<value>& args) {
    reset();
    object_header* o = heap_.object_of(callable);
    if (o == nullptr || o->kind != obj_kind::closure) {
        throw vm_error("task_spawn expects a function", 0, "type");
    }
    if (o->type_id >= program_.functions.size()) {
        throw fatal_error("task function is missing from the program", 0);
    }
    const function_info& f = program_.functions[o->type_id];
    const bool has_env = closure_has_env(o);
    const std::size_t hidden = has_env ? 1 : 0;
    const std::size_t supplied = args.size() + hidden;
    if (supplied < f.min_arity || supplied > f.arity) {
        const std::size_t shown_min =
            f.min_arity > hidden ? f.min_arity - hidden : 0;
        const std::size_t shown_max =
            f.arity > hidden ? f.arity - hidden : 0;
        throw vm_error("task function expects " + std::to_string(shown_min) +
                           " to " + std::to_string(shown_max) + " arguments",
                       0, "type");
    }
    if (options_.stack_limit <= f.slots) {
        throw vm_error("task needs more stack than the limit", 0, "range");
    }

    frames_.push_back(frame_info{o->type_id, 0, 0});
    state.frame_base = 0;
    // a closure keeps itself in slot zero so load_capture can find its
    // environment. plain function values have no hidden slot.
    if (has_env) {
        push(callable);
    }
    for (value v : args) {
        push(v);
    }
    for (std::uint16_t i = static_cast<std::uint16_t>(supplied); i < f.slots;
         ++i) {
        push(null_value);
    }
    pc_ = f.entry;
    running_ = true;
}

value vm::execute() {
    while (running_ && !frames_.empty()) {
        if (options_.yield_interval != 0 && runtime_ != nullptr) {
            if (++yield_counter_ >= options_.yield_interval) {
                yield_counter_ = 0;
                runtime_->yield();
            }
        }
        // every single instruction asks the profiler which block it belongs to before it is even decoded
        int id = profiler_.block_at(pc_);
        if (id >= 0) {
            block_info& b = profiler_.block(static_cast<std::size_t>(id));
            ++b.hits;
            if (options_.jit) {
                if (!b.attempted && b.hits >= options_.hot_threshold) {
                    // a block gets exactly one compile attempt, so a failed compilation is never retried
                    b.attempted = true;
                    b.compiled = jit_->compile(static_cast<std::size_t>(id), b.start, b.end);
                    if (options_.trace && b.compiled) {
                        *out_ << "jit: block " << b.start << ".." << b.end
                              << " after " << b.hits << " hits\n";
                    }
                }
                // The interpreter stays in charge until a block has earned enough heat to justify native code.
                // only enter native code when compilation actually succeeded.
                // a hot block is not entitled to a promotion just for showing up often.
                if (b.compiled) {
                    // a block that ends at a call or a return reports the work
                    // it could not do itself instead of guessing at vm frames
                    state.signal = 0;
                    std::uint32_t next = jit_->run(static_cast<std::size_t>(id), &state);
                    ++stats_.jit_blocks;
                    if (state.signal == static_cast<std::uint32_t>(jit_signal::return_value)) {
                        do_return();
                        continue;
                    }
                    if (state.signal == static_cast<std::uint32_t>(jit_signal::call)) {
                        call_function(state.call_fn, state.call_argc, state.call_ret);
                        continue;
                    }
                    // a bail at the first instruction of the block would send
                    // the loop straight back into the same native code, so run
                    // that one instruction in the interpreter instead
                    if (state.signal == static_cast<std::uint32_t>(jit_signal::bail)) {
                        pc_ = next;
                        step_checked();
                        continue;
                    }
                    pc_ = next;
                    continue;
                }
            }
        }
        step_checked();
    }

    return result_;
}

void vm::collect_gc() {
    heap_.collect(state.stack, state.sp, globals_->data(), globals_->size());
    ++stats_.gc_collections;
    std::size_t live = heap_.live_bytes();
    // the next collection waits for twice the live size, so a heap that keeps growing keeps moving the goal
    next_gc_ = std::max<std::size_t>(options_.gc_threshold, live * 2);
    if (next_gc_ == 0) {
        next_gc_ = 1;
    }
}

void vm::step_checked() {
    try {
        step();
    } catch (const fatal_error&) {
        throw;
    } catch (const verify_error& e) {
        throw fatal_error(e.what(), e.pc);
    } catch (const vm_error& e) {
        if (e.final) {
            throw;
        }
        dispatch_error(e, nullptr);
    }
}

void vm::dispatch_error(const vm_error& e, const char* source) {
    std::string name = e.name;
    if ((name.empty() || name == "runtime") && source != nullptr) {
        name = source;
    }
    if (name.empty()) {
        name = "runtime";
    }
    if (handlers_.empty()) {
        // a handler would have received the object, so this is the terminal
        // path. keep the category and code on the exception for the cli.
        throw vm_error(errors::describe_uncaught(e, name), e.pc, e.kind, name,
                       e.code, true);
    }

    value object = null_value;
    try {
        // the trace is taken before throw_value unwinds, because after that the
        // frames that produced the error no longer exist
        object = errors::make_error(
            heap_, e.what(), e.kind, name, e.code, e.pc,
            errors::capture_trace(*this, static_cast<std::uint32_t>(e.pc)));
    } catch (const allocation_error&) {
        throw fatal_error("out of memory while raising an error", e.pc);
    }
    throw_value(object, static_cast<std::uint32_t>(e.pc));
}

void vm::step() {
    // one opcode, one unit. a budget that counts only some instructions is
    // just a delay before the same crash
    if (options_.fuel != 0 && stats_.interpreted_ops >= options_.fuel) {
        std::string message = "fuel exhausted after " +
                              std::to_string(options_.fuel) + " instruction";
        if (options_.fuel != 1) {
            message += "s";
        }
        throw fatal_error(std::move(message), pc_);
    }
    // the bytes are decoded again for every instruction, even the ones the profiler walked earlier
    instruction in = decode(program_.code.data(), program_.code.size(), pc_);
    std::uint32_t here = pc_;
    std::uint32_t next = pc_ + in.size;
    pc_ = next;
    ++stats_.interpreted_ops;

    switch (in.code) {
    case op::nop:
        break;
    case op::push_int:
        push(make_int(in.imm));
        break;
    case op::push_real: {
        double d = 0.0;
        // the double rides inside the integer immediate and is memcpy'd back out here
        std::memcpy(&d, &in.imm, sizeof(d));
        push(with_gc([&] { return make_real_value(heap_, d); }));
        break;
    }
    case op::push_null:
        push(null_value);
        break;
    case op::push_string:
        push(alloc_string(in.data, in.data_len));
        break;
    case op::pop:
        (void)pop();
        break;
    case op::dup:
        push(peek());
        break;
    case op::swap: {
        value a = pop();
        value b = pop();
        push(a);
        push(b);
        break;
    }
    case op::load_local: {
        std::size_t at = static_cast<std::size_t>(frames_.back().base) + in.slot;
        push(state.stack[at]);
        break;
    }
    case op::store_local: {
        std::size_t at = static_cast<std::size_t>(frames_.back().base) + in.slot;
        state.stack[at] = pop();
        break;
    }
    case op::load_global: {
        if (in.slot >= globals_->size()) {
            throw fatal_error("global out of range", here);
        }
        push((*globals_)[in.slot]);
        break;
    }
    case op::store_global: {
        if (in.slot >= globals_->size()) {
            throw fatal_error("global out of range", here);
        }
        (*globals_)[in.slot] = pop();
        break;
    }
    case op::add: {
        value b = peek();
        value a = state.stack[state.sp - 2];
        value r = with_gc([&] { return builtin_add(a, b, heap_, here); });
        state.sp -= 2;
        push(r);
        break;
    }
    case op::sub: {
        value b = peek();
        value a = state.stack[state.sp - 2];
        value r = with_gc([&] { return numeric_sub(a, b, heap_, here); });
        state.sp -= 2;
        push(r);
        break;
    }
    case op::mul: {
        value b = peek();
        value a = state.stack[state.sp - 2];
        value r = with_gc([&] { return numeric_mul(a, b, heap_, here); });
        state.sp -= 2;
        push(r);
        break;
    }
    case op::div: {
        value b = peek();
        value a = state.stack[state.sp - 2];
        value r = with_gc([&] { return numeric_div(a, b, heap_, here); });
        state.sp -= 2;
        push(r);
        break;
    }
    case op::mod: {
        value b = peek();
        value a = state.stack[state.sp - 2];
        value r = with_gc([&] { return numeric_mod(a, b, heap_, here); });
        state.sp -= 2;
        push(r);
        break;
    }
    case op::neg: {
        value a = peek();
        value r = with_gc([&] { return numeric_neg(a, heap_, here); });
        --state.sp;
        push(r);
        break;
    }
    case op::band: {
        std::int64_t b = want_int(pop(), here, "band");
        std::int64_t a = want_int(pop(), here, "band");
        push(make_int(a & b));
        break;
    }
    case op::bor: {
        std::int64_t b = want_int(pop(), here, "bor");
        std::int64_t a = want_int(pop(), here, "bor");
        push(make_int(a | b));
        break;
    }
    case op::bxor: {
        std::int64_t b = want_int(pop(), here, "bxor");
        std::int64_t a = want_int(pop(), here, "bxor");
        push(make_int(a ^ b));
        break;
    }
    case op::shl: {
        std::int64_t b = want_int(pop(), here, "shl");
        std::int64_t a = want_int(pop(), here, "shl");
        std::uint64_t bits = static_cast<std::uint64_t>(a) << (b & 63);
        push(make_int(static_cast<std::int64_t>(bits)));
        break;
    }
    case op::shr: {
        std::int64_t b = want_int(pop(), here, "shr");
        std::int64_t a = want_int(pop(), here, "shr");
        push(make_int(a >> (b & 63)));
        break;
    }
    case op::eq: {
        value b = pop();
        value a = pop();
        push(make_bool(value_equal(a, b, heap_)));
        break;
    }
    case op::ne: {
        value b = pop();
        value a = pop();
        push(make_bool(!value_equal(a, b, heap_)));
        break;
    }
    case op::lt:
    case op::le:
    case op::gt:
    case op::ge: {
        value b = pop();
        value a = pop();
        bool r = false;
        bool ordered = true;
        int c = 0;
        if (is_number_value(a, heap_) && is_number_value(b, heap_)) {
            number_order o = numeric_compare(a, b, heap_, here);
            if (o == number_order::unordered) {
                ordered = false;
            } else if (o == number_order::less) {
                c = -1;
            } else if (o == number_order::greater) {
                c = 1;
            }
        } else {
            c = value_compare(a, b, heap_, here);
        }
        if (ordered) {
            if (in.code == op::lt) r = c < 0;
            if (in.code == op::le) r = c <= 0;
            if (in.code == op::gt) r = c > 0;
            if (in.code == op::ge) r = c >= 0;
        }
        push(make_bool(r));
        break;
    }
    case op::lnot: {
        value a = pop();
        push(make_bool(!value_truthy(a, heap_)));
        break;
    }
    case op::jmp:
        pc_ = in.target;
        break;
    case op::jz:
    case op::jnz: {
        value cond = pop();
        bool take = !value_truthy(cond, heap_);
        if (in.code == op::jnz) {
            take = !take;
        }
        if (take) {
            pc_ = in.target;
        }
        break;
    }
    case op::call:
        call_function(in.fn, in.argc, next);
        break;
    case op::call_method: {
        // the method table uses max uint16 as "no such method", so every call pays for a sentinel check
        if (static_cast<std::size_t>(in.argc) + 1 > state.sp) {
            throw fatal_error("method call is missing arguments", here);
        }
        if (in.argc == std::numeric_limits<std::uint16_t>::max()) {
            throw fatal_error("argument count overflow", here);
        }
        value receiver = state.stack[state.sp - in.argc - 1];
        object_header* o = heap_.object_of(receiver);
        if (o == nullptr || o->kind != obj_kind::record) {
            throw vm_error("method call on a non record", here, "type");
        }
        if (o->type_id >= program_.structs.size()) {
            throw fatal_error("record has an unknown type", here);
        }
        const struct_info& info = program_.structs[o->type_id];
        std::uint16_t fn = std::numeric_limits<std::uint16_t>::max();
        if (in.slot < info.method_index.size()) {
            fn = info.method_index[in.slot];
        }
        if (fn == std::numeric_limits<std::uint16_t>::max()) {
            std::string name = in.slot < program_.members.size()
                                   ? program_.members[in.slot]
                                   : std::to_string(in.slot);
            throw vm_error("no method " + name + " on " + display_symbol_name(info.name), here, "method");
        }
        call_function(fn, static_cast<std::uint16_t>(in.argc + 1), next);
        break;
    }
    case op::call_member: {
        if (static_cast<std::size_t>(in.argc) + 1 > state.sp) {
            throw fatal_error("member call is missing arguments", here);
        }
        if (in.argc == std::numeric_limits<std::uint16_t>::max()) {
            throw fatal_error("argument count overflow", here);
        }
        std::size_t rec_at = state.sp - in.argc - 1;
        value receiver = state.stack[rec_at];
        object_header* o = heap_.object_of(receiver);
        if (o == nullptr || o->kind != obj_kind::record) {
            throw vm_error("member call on a non record", here, "type");
        }
        if (o->type_id >= program_.structs.size()) {
            throw fatal_error("record has an unknown type", here);
        }
        const struct_info& info = program_.structs[o->type_id];
        std::uint16_t fn = std::numeric_limits<std::uint16_t>::max();
        if (in.slot < info.method_index.size()) {
            fn = info.method_index[in.slot];
        }
        if (fn != std::numeric_limits<std::uint16_t>::max()) {
            call_function(fn, static_cast<std::uint16_t>(in.argc + 1), next);
            break;
        }
        // no method of that name, so the member must be a function valued
        // field. call it the same way call_value would.
        std::uint16_t at = std::numeric_limits<std::uint16_t>::max();
        if (in.slot < info.field_index.size()) {
            at = info.field_index[in.slot];
        }
        if (at == std::numeric_limits<std::uint16_t>::max() || at >= o->length) {
            std::string name = in.slot < program_.members.size()
                                   ? program_.members[in.slot]
                                   : std::to_string(in.slot);
            throw vm_error("no method or field " + name + " on " +
                               display_symbol_name(info.name),
                           here, "field");
        }
        value callee = record_data(o)[at];
        // the field turned out to hold a closure, so it is called with the receiver still sitting in slot zero
        object_header* c = heap_.object_of(callee);
        if (c == nullptr || c->kind != obj_kind::closure) {
            throw vm_error("member is not callable", here, "type");
        }
        if (c->type_id >= program_.functions.size()) {
            throw fatal_error("function value points at a missing function", here);
        }
        state.stack[rec_at] = callee;
        if (closure_has_env(c)) {
            call_function(static_cast<std::uint16_t>(c->type_id),
                          static_cast<std::uint16_t>(in.argc + 1), next);
        } else {
            for (std::uint16_t i = 0; i < in.argc; ++i) {
                state.stack[rec_at + i] = state.stack[rec_at + 1 + i];
            }
            --state.sp;
            call_function(static_cast<std::uint16_t>(c->type_id), in.argc, next);
        }
        break;
    }
    case op::call_native: {
        // a native gets a raw pointer into the operand stack and the interpreter fixes the stack pointer afterwards
        const native_entry* e = native_by_id(in.slot);
        if (e == nullptr) {
            throw fatal_error("call to a missing native", here);
        }
        if (!native_accepts(*e, in.argc)) {
            throw fatal_error("native argument count mismatch", here);
        }
        if (native_is_unbound_stub(e->fn)) {
            throw vm_error(std::string("extern native is not bound: ") + e->name +
                               "; register the binding before running",
                           here);
        }
        if (in.argc > state.sp) {
            throw fatal_error("native call is missing arguments", here);
        }
        native_context ctx{heap_, here, out_, &options_.program_args};
        ctx.code = &program_;
        ctx.runtime = runtime_;
        ctx.allow_process = options_.allow_process;
        ctx.allow_fs_read = options_.allow_fs_read;
        ctx.allow_fs_write = options_.allow_fs_write;
        ctx.allow_net = options_.allow_net;
        ctx.allow_env = options_.allow_env;
        value r = null_value;
        try {
            r = e->fn(ctx, state.stack + (state.sp - in.argc), in.argc);
        } catch (const fatal_error&) {
            throw;
        } catch (const vm_error& err) {
            // a native cannot see the handler stack. hand the error back to the
            // dispatcher with the native name attached, then leave the stack in
            // whatever shape the catch target expects. dispatch_error only
            // returns when a handler took the error.
            dispatch_error(err, e->name);
            break;
        }
        state.sp -= in.argc;
        push(r);
        if (ctx.exit_requested) {
            exit_requested_ = true;
            exit_code_ = ctx.exit_code;
            result_ = null_value;
            running_ = false;
        }
        break;
    }
    case op::make_closure: {
        if (in.fn >= program_.functions.size()) {
            throw fatal_error("closure body is missing", here);
        }
        if (in.count > state.sp) {
            throw fatal_error("closure is missing captured values", here);
        }
        value cl = with_gc([&] {
            object_header* o = heap_.alloc_closure(
                in.fn, state.stack + (state.sp - in.count), in.count, true);
            return make_obj(o);
        });
        state.sp -= in.count;
        push(cl);
        break;
    }
    case op::make_function: {
        if (in.fn >= program_.functions.size()) {
            throw fatal_error("function value is missing", here);
        }
        value cl = with_gc([&] {
            return make_obj(heap_.alloc_closure(in.fn, nullptr, 0, false));
        });
        push(cl);
        break;
    }
    case op::load_capture: {
        value cl = pop();
        object_header* o = heap_.object_of(cl);
        if (o == nullptr || o->kind != obj_kind::closure) {
            throw fatal_error("capture read on a non closure", here);
        }
        if (in.slot >= o->length) {
            throw fatal_error("capture index out of range", here);
        }
        push(closure_data(o)[in.slot]);
        break;
    }
    case op::store_capture: {
        value cl = pop();
        value v = pop();
        object_header* o = heap_.object_of(cl);
        if (o == nullptr || o->kind != obj_kind::closure) {
            throw fatal_error("capture write on a non closure", here);
        }
        if (in.slot >= o->length) {
            throw fatal_error("capture index out of range", here);
        }
        closure_data(o)[in.slot] = v;
        break;
    }
    case op::new_cell: {
        if (state.sp == 0) {
            throw fatal_error("cell is missing a value", here);
        }
        // keep the value on the operand stack while the cell allocates, so a
        // collection triggered by the allocation can still see it
        value v = state.stack[state.sp - 1];
        value cell = with_gc([&] { return make_obj(heap_.alloc_cell(v)); });
        state.stack[state.sp - 1] = cell;
        break;
    }
    case op::load_cell: {
        value v = pop();
        object_header* o = heap_.object_of(v);
        if (o == nullptr || o->kind != obj_kind::cell) {
            throw fatal_error("cell read on a non cell", here);
        }
        push(cell_data(o)[0]);
        break;
    }
    case op::store_cell: {
        value cell = pop();
        value v = pop();
        object_header* o = heap_.object_of(cell);
        if (o == nullptr || o->kind != obj_kind::cell) {
            throw fatal_error("cell write on a non cell", here);
        }
        cell_data(o)[0] = v;
        break;
    }
    case op::call_value: {
        if (static_cast<std::size_t>(in.argc) + 1 > state.sp) {
            throw fatal_error("function value call is missing arguments", here);
        }
        std::size_t fn_at = state.sp - in.argc - 1;
        value callee = state.stack[fn_at];
        object_header* o = heap_.object_of(callee);
        if (o == nullptr || o->kind != obj_kind::closure) {
            throw vm_error("call_value expects a function", here, "type");
        }
        if (o->type_id >= program_.functions.size()) {
            throw fatal_error("function value points at a missing function", here);
        }
        if (closure_has_env(o)) {
            if (in.argc == std::numeric_limits<std::uint16_t>::max()) {
                throw fatal_error("argument count overflow", here);
            }
            call_function(static_cast<std::uint16_t>(o->type_id),
                          static_cast<std::uint16_t>(in.argc + 1), next);
        } else {
            // a plain function value carries no hidden environment slot, so
            // shift the arguments down over the callee before entering it
            for (std::uint16_t i = 0; i < in.argc; ++i) {
                state.stack[fn_at + i] = state.stack[fn_at + 1 + i];
            }
            --state.sp;
            call_function(static_cast<std::uint16_t>(o->type_id), in.argc, next);
        }
        break;
    }
    case op::ret:
        do_return();
        break;
    case op::new_list: {
        value list = alloc_list(in.count);
        state.sp -= in.count;
        push(list);
        break;
    }
    case op::new_struct: {
        if (in.slot >= program_.structs.size()) {
            throw fatal_error("new_struct with a missing type", here);
        }
        if (in.count > state.sp) {
            throw fatal_error("new_struct is missing fields", here);
        }
        const struct_info& info = program_.structs[in.slot];
        if (info.fields.size() != in.count) {
            throw fatal_error("new_struct field count mismatch", here);
        }
        for (std::uint16_t i = 0; i < in.count; ++i) {
            if (i >= info.field_types.size() || info.field_types[i].empty()) {
                continue;
            }
            value item = state.stack[state.sp - in.count + i];
            types::check_result result =
                types::check_value(item, info.field_types[i], program_, heap_);
            if (!result.ok) {
                const std::string field =
                    i < info.fields.size() ? info.fields[i]
                                           : std::to_string(i);
                throw vm_error("field " + field + " of " +
                                   display_symbol_name(info.name) + ": " +
                                   result.message,
                               here, "type", "new_struct");
            }
        }
        value rec = with_gc([&] {
            object_header* o = heap_.alloc_record(in.slot, in.count);
            value* dst = record_data(o);
            for (std::uint16_t i = 0; i < in.count; ++i) {
                dst[i] = state.stack[state.sp - in.count + i];
            }
            return make_obj(o);
        });
        state.sp -= in.count;
        push(rec);
        break;
    }
    case op::load_field: {
        // every field read walks the type's index table before it can touch the record
        value rec = pop();
        object_header* o = heap_.object_of(rec);
        if (o == nullptr || o->kind != obj_kind::record) {
            throw vm_error("field read on a non record", here, "type");
        }
        if (o->type_id >= program_.structs.size()) {
            throw fatal_error("record has an unknown type", here);
        }
        const struct_info& info = program_.structs[o->type_id];
        std::uint16_t at = std::numeric_limits<std::uint16_t>::max();
        if (in.slot < info.field_index.size()) {
            at = info.field_index[in.slot];
        }
        if (at == std::numeric_limits<std::uint16_t>::max() || at >= o->length) {
            std::string name = in.slot < program_.members.size()
                                   ? program_.members[in.slot]
                                   : std::to_string(in.slot);
            throw vm_error("no field " + name + " on " + display_symbol_name(info.name), here, "field");
        }
        push(record_data(o)[at]);
        break;
    }
    case op::store_field: {
        value item = pop();
        value rec = pop();
        object_header* o = heap_.object_of(rec);
        if (o == nullptr || o->kind != obj_kind::record) {
            throw vm_error("field write on a non record", here, "type");
        }
        if (o->type_id >= program_.structs.size()) {
            throw fatal_error("record has an unknown type", here);
        }
        const struct_info& info = program_.structs[o->type_id];
        std::uint16_t at = std::numeric_limits<std::uint16_t>::max();
        if (in.slot < info.field_index.size()) {
            at = info.field_index[in.slot];
        }
        if (at == std::numeric_limits<std::uint16_t>::max() || at >= o->length) {
            std::string name = in.slot < program_.members.size()
                                   ? program_.members[in.slot]
                                   : std::to_string(in.slot);
            throw vm_error("no field " + name + " on " + display_symbol_name(info.name), here, "field");
        }
        if (at < info.field_types.size() && !info.field_types[at].empty()) {
            types::check_result result =
                types::check_value(item, info.field_types[at], program_, heap_);
            if (!result.ok) {
                const std::string field =
                    at < info.fields.size() ? info.fields[at]
                                            : std::to_string(at);
                throw vm_error("field " + field + " of " +
                                   display_symbol_name(info.name) + ": " +
                                   result.message,
                               here, "type", "store_field");
            }
        }
        record_data(o)[at] = item;
        break;
    }
    case op::load_index: {
        value index = pop();
        value container = pop();
        push(builtin_load_index(container, index, heap_, here));
        break;
    }
    case op::store_index: {
        value item = peek();
        value index = state.stack[state.sp - 2];
        value container = state.stack[state.sp - 3];
        object_header* target = heap_.object_of(container);
        if (target != nullptr && target->kind == obj_kind::map) {
            // map_set can grow the map and trigger a collection, so the three
            // operands stay rooted on the vm stack for the whole write.
            with_gc_void([&] {
                builtin_store_index(container, index, item, heap_, here);
            });
            state.sp -= 3;
            break;
        }
        state.sp -= 3;
        builtin_store_index(container, index, item, heap_, here);
        break;
    }
    case op::len: {
        value v = pop();
        push(builtin_len(v, heap_, here));
        break;
    }
    case op::print: {
        value v = pop();
        builtin_print(*out_, v, heap_, here);
        break;
    }
    case op::gc:
        collect_gc();
        break;
    case op::str_concat: {
        value b = peek();
        value a = state.stack[state.sp - 2];
        value r = with_gc([&] { return builtin_str_concat(a, b, heap_, here); });
        state.sp -= 2;
        push(r);
        break;
    }
    case op::str_slice: {
        value end = peek();
        value start = state.stack[state.sp - 2];
        value s = state.stack[state.sp - 3];
        value r = with_gc([&] { return builtin_slice(s, start, end, heap_, here); });
        state.sp -= 3;
        push(r);
        break;
    }
    case op::str_find: {
        value needle = pop();
        value s = pop();
        push(builtin_str_find(s, needle, heap_, here));
        break;
    }
    case op::to_string: {
        value a = peek();
        value r = with_gc([&] { return builtin_to_string(a, heap_, here); });
        state.sp -= 1;
        push(r);
        break;
    }
    case op::to_int: {
        value a = pop();
        push(builtin_to_int(a, heap_, here));
        break;
    }
    case op::list_push: {
        value v = peek();
        value list = state.stack[state.sp - 2];
        with_gc_void([&] { builtin_list_push(list, v, heap_, here); });
        // drop the pushed value, the list stays on top for chaining
        --state.sp;
        break;
    }
    case op::list_pop: {
        value list = pop();
        push(builtin_list_pop(list, heap_, here));
        break;
    }
    case op::list_insert: {
        value v = peek();
        value index = state.stack[state.sp - 2];
        value list = state.stack[state.sp - 3];
        with_gc_void([&] { builtin_list_insert(list, index, v, heap_, here); });
        state.sp -= 2;
        break;
    }
    case op::list_remove: {
        value index = pop();
        value list = pop();
        push(builtin_list_remove(list, index, heap_, here));
        break;
    }
    case op::new_map: {
        push(alloc_map());
        break;
    }
    case op::map_get: {
        value key = pop();
        value map = pop();
        push(builtin_map_get(map, key, heap_, here));
        break;
    }
    case op::map_set: {
        value v = peek();
        value key = state.stack[state.sp - 2];
        value map = state.stack[state.sp - 3];
        with_gc_void([&] { builtin_map_set(map, key, v, heap_, here); });
        // drop key and value, the map stays on top for chaining
        state.sp -= 2;
        break;
    }
    case op::map_has: {
        value key = pop();
        value map = pop();
        push(builtin_map_has(map, key, heap_, here));
        break;
    }
    case op::map_delete: {
        value key = pop();
        value map = pop();
        push(builtin_map_delete(map, key, heap_, here));
        break;
    }
    case op::map_len: {
        value map = pop();
        push(builtin_map_len(map, heap_, here));
        break;
    }
    case op::map_clear: {
        value map = pop();
        push(builtin_map_clear(map, heap_, here));
        break;
    }
    case op::map_get_or: {
        value fallback = pop();
        value key = pop();
        value map = pop();
        push(builtin_map_get_or(map, key, fallback, heap_, here));
        break;
    }
    case op::map_keys:
    case op::map_values: {
        // the map is left on the stack while the result list is allocated so
        // a collection kicked off by the allocation keeps it alive
        value map = peek();
        object_header* o = heap_.object_of(map);
        if (o == nullptr || o->kind != obj_kind::map) {
            throw vm_error("keys/values expect a map", here, "type");
        }
        std::uint32_t pairs = o->length / 2;
        value list = alloc_list_raw(pairs);
        object_header* lo = heap_.object_of(list);
        value* dst = list_data(lo);
        bool want_keys = in.code == op::map_keys;
        // keys and values share a case, and the only difference is which half of each pair gets copied
        for (std::uint32_t i = 0; i < pairs; ++i) {
            dst[i] = o->items[2 * i + (want_keys ? 0 : 1)];
        }
        pop();
        push(list);
        break;
    }
    case op::iter_keys: {
        // a map iterates its keys, lists and strings iterate themselves
        value container = peek();
        object_header* o = heap_.object_of(container);
        if (o != nullptr && o->kind == obj_kind::map) {
            std::uint32_t pairs = o->length / 2;
            value list = alloc_list_raw(pairs);
            object_header* lo = heap_.object_of(list);
            value* dst = list_data(lo);
            for (std::uint32_t i = 0; i < pairs; ++i) {
                dst[i] = o->items[2 * i];
            }
            pop();
            push(list);
        }
        break;
    }
    case op::iter_pairs: {
        // maps yield key, value in insertion order. lists and strings yield
        // index, element. the result is interleaved so a loop steps by two.
        value container = peek();
        object_header* o = heap_.object_of(container);
        if (o == nullptr) {
            break;
        }
        if (o->kind == obj_kind::map || o->kind == obj_kind::list) {
            std::uint32_t n = o->kind == obj_kind::map ? o->length / 2
                                                       : o->length;
            if (n > std::numeric_limits<std::uint32_t>::max() / 2) {
                throw vm_error("container is too large to iterate", here, "range");
            }
            value list = alloc_list_raw(n * 2);
            object_header* lo = heap_.object_of(list);
            value* dst = list_data(lo);
            for (std::uint32_t i = 0; i < n; ++i) {
                if (o->kind == obj_kind::map) {
                    dst[2 * i] = o->items[2 * i];
                    dst[2 * i + 1] = o->items[2 * i + 1];
                } else {
                    dst[2 * i] = make_int(static_cast<std::int64_t>(i));
                    dst[2 * i + 1] = o->items[i];
                }
            }
            pop();
            push(list);
        } else if (o->kind == obj_kind::string) {
            std::uint32_t n = o->length;
            if (n > std::numeric_limits<std::uint32_t>::max() / 2) {
                throw vm_error("string is too large to iterate", here, "range");
            }
            value list = alloc_list_raw(n * 2);
            // root the list while allocating one string per character, so a
            // collection during an allocation cannot free the half built list
            push(list);
            for (std::uint32_t i = 0; i < n; ++i) {
                value ch = builtin_load_index(
                    container, make_int(static_cast<std::int64_t>(i)), heap_,
                    here);
                object_header* lo = heap_.object_of(list);
                value* dst = list_data(lo);
                dst[2 * i] = make_int(static_cast<std::int64_t>(i));
                dst[2 * i + 1] = ch;
            }
            state.stack[state.sp - 2] = list;
            // the pushed list was only there to keep the allocation alive, so the container below it is overwritten and the pointer walks back
            --state.sp;
        }
        break;
    }
    case op::contains: {
        value container = pop();
        value needle = pop();
        push(builtin_contains(container, needle, heap_, here));
        break;
    }
    case op::check_type: {
        if (state.sp == 0) {
            throw fatal_error("check_type is missing a value", here);
        }
        value v = state.stack[state.sp - 1];
        const std::string encoded(reinterpret_cast<const char*>(in.data),
                                  in.data_len);
        types::check_result result =
            types::check_value(v, encoded, program_, heap_);
        if (!result.ok) {
            throw vm_error(result.message, here, "type", "check_type");
        }
        break;
    }
    case op::str_upper: {
        value s = pop();
        push(builtin_str_upper(s, heap_, here));
        break;
    }
    case op::str_lower: {
        value s = pop();
        push(builtin_str_lower(s, heap_, here));
        break;
    }
    case op::str_trim: {
        value s = pop();
        push(builtin_str_trim(s, heap_, here));
        break;
    }
    case op::str_starts: {
        value prefix = pop();
        value s = pop();
        push(builtin_str_starts(s, prefix, heap_, here));
        break;
    }
    case op::str_ends: {
        value suffix = pop();
        value s = pop();
        push(builtin_str_ends(s, suffix, heap_, here));
        break;
    }
    case op::str_contains: {
        value needle = pop();
        value s = pop();
        push(builtin_str_contains(s, needle, heap_, here));
        break;
    }
    case op::str_replace: {
        value with = pop();
        value needle = pop();
        value s = pop();
        push(builtin_str_replace(s, needle, with, heap_, here));
        break;
    }
    case op::str_repeat: {
        value count = pop();
        value s = pop();
        push(builtin_str_repeat(s, count, heap_, here));
        break;
    }
    case op::chr: {
        value v = pop();
        push(builtin_chr(v, heap_, here));
        break;
    }
    case op::ord: {
        value v = pop();
        push(builtin_ord(v, heap_, here));
        break;
    }
    case op::assert_value: {
        value v = peek();
        if (!value_truthy(v, heap_)) {
            throw vm_error("assertion failed", here, "assert");
        }
        break;
    }
    case op::try_begin: {
        constexpr std::size_t max_handlers = 16384;
        if (handlers_.size() >= max_handlers) {
            throw fatal_error("exception handler overflow", here);
        }
        // the handler stores the frame index and stack height, because unwinding has to restore both
        handlers_.push(exception_handler{
            in.target, static_cast<std::uint32_t>(frames_.size() - 1),
            static_cast<std::size_t>(state.sp)});
        break;
    }
    case op::try_end:
        // only the innermost handler is checked, so a try in an outer frame cannot be closed from here
        if (handlers_.empty() ||
            handlers_.top().frame != frames_.size() - 1) {
            throw fatal_error("try_end without a matching try", here);
        }
        handlers_.pop();
        break;
    case op::throw_value: {
        value ex = pop();
        throw_value(ex, here);
        break;
    }
    case op::to_real: {
        value a = peek();
        value r = with_gc([&] { return builtin_to_real(a, heap_, here); });
        --state.sp;
        push(r);
        break;
    }
    // five unary math opcodes share a case and then pay for a chain of comparisons to find themselves
    case op::math_sqrt:
    case op::math_abs:
    case op::math_floor:
    case op::math_ceil:
    case op::math_round: {
        value a = peek();
        value r = with_gc([&] {
            if (in.code == op::math_sqrt) return builtin_sqrt(a, heap_, here);
            if (in.code == op::math_abs) return builtin_abs(a, heap_, here);
            if (in.code == op::math_floor) return builtin_floor(a, heap_, here);
            if (in.code == op::math_ceil) return builtin_ceil(a, heap_, here);
            return builtin_round(a, heap_, here);
        });
        --state.sp;
        push(r);
        break;
    }
    case op::math_pow:
    case op::math_min:
    case op::math_max: {
        value b = peek();
        value a = state.stack[state.sp - 2];
        value r = with_gc([&] {
            if (in.code == op::math_pow) return builtin_pow(a, b, heap_, here);
            if (in.code == op::math_min) return builtin_min(a, b, heap_, here);
            return builtin_max(a, b, heap_, here);
        });
        state.sp -= 2;
        push(r);
        break;
    }
    case op::halt:
        // halt takes whatever happens to be on top of the stack and calls it the program result
        result_ = state.sp > 0 ? peek() : null_value;
        running_ = false;
        break;
    default:
        throw fatal_error("bad opcode", here);
    }
}

void vm::push(value v) {
    if (state.sp >= stack_data_.size()) {
        throw fatal_error("operand stack overflow", pc_);
    }
    state.stack[state.sp++] = v;
}

value vm::pop() {
    if (state.sp == 0) {
        throw fatal_error("operand stack underflow", pc_);
    }
    return state.stack[--state.sp];
}

value vm::peek() const {
    if (state.sp == 0) {
        throw fatal_error("operand stack empty", pc_);
    }
    return state.stack[state.sp - 1];
}

void vm::call_function(std::uint16_t fn, std::uint16_t argc, std::uint32_t ret_pc) {
    if (fn >= program_.functions.size()) {
        throw fatal_error("call to missing function", pc_);
    }
    constexpr std::size_t max_frames = 16384;
    if (frames_.size() >= max_frames) {
        throw fatal_error("call stack overflow", pc_);
    }
    const function_info& f = program_.functions[fn];
    if (argc < f.min_arity || argc > f.arity) {
        throw fatal_error("argument count mismatch", pc_);
    }
    if (state.sp < argc) {
        throw fatal_error("missing call arguments", pc_);
    }
    std::uint32_t base = static_cast<std::uint32_t>(state.sp - argc);
    for (std::uint16_t i = argc; i < f.slots; ++i) {
        push(null_value);
    }
    frames_.push_back(frame_info{fn, base, ret_pc});
    state.frame_base = base;
    pc_ = f.entry;
}

void vm::do_return() {
    // the return value is popped first so the stack pointer can then drop straight to the frame base
    value r = pop();
    frame_info fr = frames_.back();
    frames_.pop_back();
    handlers_.drop_from_frame(static_cast<std::uint32_t>(frames_.size()));
    state.sp = fr.base;
    if (frames_.empty()) {
        result_ = r;
        running_ = false;
        state.frame_base = 0;
        return;
    }
    push(r);
    pc_ = fr.return_pc;
    state.frame_base = frames_.back().base;
}

void vm::throw_value(value ex, std::uint32_t where) {
    // walk the handler stack from the newest entry. a handler in an outer
    // frame implicitly unwinds every callee above it.
    while (!handlers_.empty()) {
        exception_handler h = handlers_.pop_top();
        if (h.frame >= frames_.size()) {
            continue;  // stale entry from a frame that already returned
        }
        while (frames_.size() > static_cast<std::size_t>(h.frame) + 1) {
            // every frame above the handler is popped without running any cleanup, because bytecode has none
            frames_.pop_back();
        }
        state.sp = h.sp;
        state.frame_base = frames_.back().base;
        push(ex);
        pc_ = h.target;
        return;
    }
    throw vm_error("uncaught exception: " + format_value(ex, heap_, where),
                   where, "exception", "runtime", 0, true);
}

void vm::maybe_collect() {
    // the live byte count is recomputed on the way into every allocation that asks
    if (options_.gc_stress || heap_.live_bytes() >= next_gc_) {
        collect_gc();
    }
}

value vm::with_gc(const std::function<value()>& work) {
    maybe_collect();
    // a failed allocation gets one collection and one retry, then it becomes a vm error
    try {
        return work();
    } catch (const allocation_error& e) {
        collect_gc();
        try {
            return work();
        } catch (const allocation_error&) {
            throw fatal_error(std::string("out of memory: ") + e.what(), pc_);
        }
    }
}

void vm::with_gc_void(const std::function<void()>& work) {
    maybe_collect();
    try {
        work();
    } catch (const allocation_error& e) {
        collect_gc();
        try {
            work();
        } catch (const allocation_error&) {
            throw fatal_error(std::string("out of memory: ") + e.what(), pc_);
        }
    }
}

value vm::alloc_string(const std::uint8_t* data, std::uint32_t len) {
    maybe_collect();
    object_header* o = nullptr;
    // strings get their own retry loop instead of going through with_gc like everything else
    try {
        o = heap_.alloc_string(data, len);
    } catch (const allocation_error& e) {
        collect_gc();
        try {
            o = heap_.alloc_string(data, len);
        } catch (const allocation_error&) {
            throw fatal_error(std::string("out of memory: ") + e.what(), pc_);
        }
    }
    return make_obj(o);
}

value vm::alloc_list(std::uint32_t count) {
    if (state.sp < count) {
        throw fatal_error("new_list underflow", pc_);
    }
    maybe_collect();
    object_header* o = nullptr;
    try {
        o = heap_.alloc_list(count);
    } catch (const allocation_error& e) {
        collect_gc();
        try {
            o = heap_.alloc_list(count);
        } catch (const allocation_error&) {
            throw fatal_error(std::string("out of memory: ") + e.what(), pc_);
        }
    }
    value* items = list_data(o);
    const value* src = state.stack + state.sp - count;
    for (std::uint32_t i = 0; i < count; ++i) {
        items[i] = src[i];
    }
    return make_obj(o);
}

value vm::alloc_list_raw(std::uint32_t count) {
    maybe_collect();
    object_header* o = nullptr;
    try {
        o = heap_.alloc_list(count, count);
    } catch (const allocation_error& e) {
        collect_gc();
        try {
            o = heap_.alloc_list(count, count);
        } catch (const allocation_error&) {
            throw fatal_error(std::string("out of memory: ") + e.what(), pc_);
        }
    }
    return make_obj(o);
}

value vm::alloc_map() {
    maybe_collect();
    object_header* o = nullptr;
    try {
        o = heap_.alloc_map();
    } catch (const allocation_error& e) {
        collect_gc();
        try {
            o = heap_.alloc_map();
        } catch (const allocation_error&) {
            throw fatal_error(std::string("out of memory: ") + e.what(), pc_);
        }
    }
    return make_obj(o);
}

}
