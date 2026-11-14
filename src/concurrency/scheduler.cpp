#include "concurrency/scheduler.h"

#include <ucontext.h>

namespace virex {

struct scheduler::fiber {
    ucontext_t ctx{};
    std::vector<char> stack;
    fiber_fn fn;
    bool started = false;
    bool finished = false;
};

scheduler* scheduler::active_ = nullptr;

static scheduler::fiber* g_running_fiber = nullptr;
static ucontext_t g_main_ctx;

static void fiber_trampoline() {
    // ucontext cant pass fat pointers through makecontext args cleanly
    // so we stash it in a global right before swapcontext, bit hacky
    scheduler::fiber* f = g_running_fiber;
    f->fn();
    f->finished = true;
    swapcontext(&f->ctx, &g_main_ctx);
}

scheduler::scheduler() {
    active_ = this;
}

scheduler::~scheduler() {
    if (active_ == this) active_ = nullptr;
}

std::size_t scheduler::spawn(fiber_fn fn, std::size_t stack_size) {
    auto f = std::make_unique<fiber>();
    f->stack.resize(stack_size);
    f->fn = std::move(fn);

    getcontext(&f->ctx);
    // the context is set up here but makecontext waits until the first switch, so spawn runs nothing
    f->ctx.uc_stack.ss_sp = f->stack.data();
    f->ctx.uc_stack.ss_size = f->stack.size();
    f->ctx.uc_link = &g_main_ctx;

    fibers_.push_back(std::move(f));
    return fibers_.size() - 1;
}

void scheduler::switch_to(std::size_t idx) {
    fiber* f = fibers_[idx].get();
    g_running_fiber = f;

    if (!f->started) {
        f->started = true;
        makecontext(&f->ctx, reinterpret_cast<void (*)()>(fiber_trampoline), 0);
    }
    // resumes right where the fiber last called yield (or starts it fresh
    // the first time), only returns here once the fiber yields or finishes
    swapcontext(&g_main_ctx, &f->ctx);
}

void scheduler::run() {
    bool any_left = true;
    while (any_left) {
        any_left = false;
        for (std::size_t i = 0; i < fibers_.size(); i++) {
            // finished fibers stay in the vector forever and get skipped by a flag on every pass
            if (!fibers_[i]->finished) {
                switch_to(i);
                if (!fibers_[i]->finished) {
                    any_left = true;
                }
            }
        }
    }
}

void scheduler::yield() {
    // yield does nothing outside a fiber, which makes it safe to call from the main context
    if (!g_running_fiber) return;
    swapcontext(&g_running_fiber->ctx, &g_main_ctx);
}

}
