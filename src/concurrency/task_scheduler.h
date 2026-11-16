#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <vector>

#include <ucontext.h>

namespace virex {

// one cooperative execution context. a task fiber owns its stack and resumes
// where it last suspended.
struct fiber_context {
    ucontext_t context{};
    std::vector<char> stack;
    std::function<void()> entry;
    bool prepared = false;
    bool entered = false;
    bool finished = false;
};

// a small context switcher around ucontext. it knows nothing about tasks or
// channels: it can create a fiber, jump into it, suspend it, and hand control
// back to the loop that drives it.
//
// the loop itself runs on a stack owned by this class. the caller only has to
// bind a loop body and call run_loop; when the body returns, control comes back
// to the caller without any fiber still running.
class task_scheduler {
public:
    task_scheduler();
    ~task_scheduler();

    task_scheduler(const task_scheduler&) = delete;
    task_scheduler& operator=(const task_scheduler&) = delete;

    // allocate a fiber stack and prepare its entry. nothing runs until resume.
    std::unique_ptr<fiber_context> create(std::size_t stack_bytes,
                                          std::function<void()> entry);
    // the function the loop runs. it is expected to return when no more work
    // can make progress.
    void bind_loop(std::function<void()> body);
    // enter the loop and return once the loop body has returned.
    void run_loop();

    // called from the loop. runs a fiber until it suspends or finishes.
    void resume(fiber_context* fiber);

    // called from a fiber. gives control back to the loop and returns when the
    // loop resumes this fiber again.
    void suspend();

    // called from a fiber that has run out of work. never returns.
    void finish_current();

    bool in_fiber() const { return current_ != nullptr; }

private:
    ucontext_t caller_{};
    ucontext_t loop_{};
    std::vector<char> loop_stack_;
    std::function<void()> loop_body_;
    fiber_context* current_ = nullptr;
    // address sanitizer needs the bounds of the stack we are switching back to
    // when the loop returns to its caller. the bounds are learned from the
    // sanitizer when the loop is entered.
    const void* caller_stack_bottom_ = nullptr;
    std::size_t caller_stack_size_ = 0;

    static void trampoline();
    static void loop_trampoline();
};

} // namespace virex
