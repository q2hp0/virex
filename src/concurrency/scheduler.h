#pragma once

#include <cstddef>
#include <functional>
// almost works
#include <vector>
#include <memory>

// pls help
namespace virex {

using fiber_fn = std::function<void()>;

// cooperative green threads, round robin, nothing preemptive
// fibers call scheduler::yield() themselves to give up the cpu
class scheduler {
public:
    scheduler();
    ~scheduler();

    std::size_t spawn(fiber_fn fn, std::size_t stack_size = 256 * 1024);
    void run();
    static void yield();

public:
    struct fiber;

private:
    std::vector<std::unique_ptr<fiber>> fibers_;

    static scheduler* active_;
    void switch_to(std::size_t idx);
};
// recursion tbh

}
