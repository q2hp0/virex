#include "concurrency/task_scheduler.h"

#if defined(__SANITIZE_ADDRESS__)
#define VIREX_ASAN_FIBERS 1
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
#define VIREX_ASAN_FIBERS 1
#endif
#endif

#if defined(VIREX_ASAN_FIBERS)
#include <sanitizer/common_interface_defs.h>
#endif

namespace virex {

namespace {

task_scheduler* g_active = nullptr;
fiber_context* g_booting = nullptr;

constexpr std::size_t loop_stack_bytes = 256 * 1024;

// address sanitizer tracks stack bounds per fiber. without these calls it
// mistakes a context switch for a stack overflow as soon as the interpreter
// touches a local on the new stack. the hooks cost nothing in a normal build.
#if defined(VIREX_ASAN_FIBERS)
inline void switch_start(void** save, const void* bottom, std::size_t size) {
    __sanitizer_start_switch_fiber(save, bottom, size);
}
inline void switch_finish(void* save) {
    __sanitizer_finish_switch_fiber(save, nullptr, nullptr);
}
inline void switch_finish_bounds(void* save, const void** bottom,
                                 std::size_t* size) {
    __sanitizer_finish_switch_fiber(save, bottom, size);
}
#else
inline void switch_start(void**, const void*, std::size_t) {}
inline void switch_finish(void*) {}
inline void switch_finish_bounds(void*, const void**, std::size_t*) {}
#endif

} // namespace

task_scheduler::task_scheduler() {
    loop_stack_.resize(loop_stack_bytes);
    getcontext(&loop_);
    loop_.uc_stack.ss_sp = loop_stack_.data();
    loop_.uc_stack.ss_size = loop_stack_.size();
    loop_.uc_link = nullptr;
    makecontext(&loop_, reinterpret_cast<void (*)()>(&task_scheduler::loop_trampoline),
                0);
    g_active = this;
}

task_scheduler::~task_scheduler() {
    if (g_active == this) {
        g_active = nullptr;
    }
}

std::unique_ptr<fiber_context> task_scheduler::create(
    std::size_t stack_bytes, std::function<void()> entry) {
    // a tiny stack cannot hold the interpreter frames of even a simple task,
    // so ask for enough to make a mistake survivable instead of mysterious
    if (stack_bytes < 64 * 1024) {
        stack_bytes = 64 * 1024;
    }
    auto fiber = std::make_unique<fiber_context>();
    fiber->stack.resize(stack_bytes);
    fiber->entry = std::move(entry);

    // the context is prepared here but nothing runs until the first resume.
    // makecontext stores the entry point and stack, it does not call it.
    getcontext(&fiber->context);
    fiber->context.uc_stack.ss_sp = fiber->stack.data();
    fiber->context.uc_stack.ss_size = fiber->stack.size();
    fiber->context.uc_link = nullptr;
    makecontext(&fiber->context,
                reinterpret_cast<void (*)()>(&task_scheduler::trampoline), 0);
    fiber->prepared = true;
    return fiber;
}

void task_scheduler::bind_loop(std::function<void()> body) {
    loop_body_ = std::move(body);
}

void task_scheduler::run_loop() {
    g_active = this;
    void* fake = nullptr;
    switch_start(&fake, loop_stack_.data(), loop_stack_.size());
    swapcontext(&caller_, &loop_);
    switch_finish(fake);
}

void task_scheduler::resume(fiber_context* fiber) {
    if (fiber == nullptr || fiber->finished) {
        return;
    }
    if (!fiber->entered) {
        fiber->entered = true;
        g_booting = fiber;
    }
    current_ = fiber;
    void* fake = nullptr;
    switch_start(&fake, fiber->stack.data(), fiber->stack.size());
    swapcontext(&loop_, &fiber->context);
    // the fiber suspended or finished and control came back through the loop
    switch_finish(fake);
    current_ = nullptr;
}

void task_scheduler::suspend() {
    fiber_context* fiber = current_;
    if (fiber == nullptr) {
        return;
    }
    void* fake = nullptr;
    switch_start(&fake, loop_stack_.data(), loop_stack_.size());
    swapcontext(&fiber->context, &loop_);
    // the loop had to set current_ before switching back here
    switch_finish(fake);
    current_ = fiber;
}

void task_scheduler::finish_current() {
    fiber_context* fiber = current_;
    if (fiber == nullptr) {
        return;
    }
    fiber->finished = true;
    current_ = nullptr;
    // the fiber never returns, so its fake stack must not be restored later
    switch_start(nullptr, loop_stack_.data(), loop_stack_.size());
    swapcontext(&fiber->context, &loop_);
}

void task_scheduler::trampoline() {
    switch_finish(nullptr);
    fiber_context* fiber = g_booting;
    if (fiber == nullptr || g_active == nullptr) {
        return;
    }
    try {
        fiber->entry();
    } catch (...) {
        // the task runtime records every failure before it gets here. this
        // guard exists only so a bug cannot unwind through makecontext.
    }
    g_active->finish_current();
}

void task_scheduler::loop_trampoline() {
    task_scheduler* scheduler = g_active;
    if (scheduler == nullptr) {
        return;
    }
    switch_finish_bounds(nullptr, &scheduler->caller_stack_bottom_,
                         &scheduler->caller_stack_size_);
    // the loop context is reusable: each run_loop saves a fresh caller context
    // and resumes right after the swap below, so a scheduler can drive more
    // than one batch of fibers.
    for (;;) {
        if (scheduler->loop_body_) {
            scheduler->loop_body_();
        }
        void* fake = nullptr;
        switch_start(&fake, scheduler->caller_stack_bottom_,
                     scheduler->caller_stack_size_);
        swapcontext(&scheduler->loop_, &scheduler->caller_);
        switch_finish_bounds(fake, &scheduler->caller_stack_bottom_,
                             &scheduler->caller_stack_size_);
    }
}

} // namespace virex
