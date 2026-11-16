#pragma once

#include "concurrency/task.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace virex {

class heap;
class vm;
struct program;

// owns every task and channel of one running program. the entry machine creates
// one runtime and all task machines share it, together with the heap and the
// global table. the runtime also owns the scheduler loop, which means a native
// can block the current task and return only when the scheduler runs it again.
class task_runtime {
public:
    explicit task_runtime(vm& root);
    ~task_runtime();

    task_runtime(const task_runtime&) = delete;
    task_runtime& operator=(const task_runtime&) = delete;

    // run the entry machine as task zero. the machine must already have its
    // entry frame installed.
    value run_root(vm& machine);

    // cooperative switch. yields to the next runnable task and returns when the
    // scheduler picks this one again.
    void yield(std::size_t pc = 0);
    void sleep(std::int64_t milliseconds, std::size_t pc);
    // suspend the current task until a channel or join wakes it. a deadlock or
    // a cancellation raises a vm_error from here.
    void block_current(std::size_t pc);

    std::int64_t spawn(value callable, const std::vector<value>& args,
                       const std::string& name);
    value join(std::int64_t id, std::size_t pc);
    bool cancel(std::int64_t id, std::size_t pc);

    std::int64_t self() const { return current_; }
    std::string state_of(std::int64_t id, std::size_t pc) const;
    bool finished(std::int64_t id, std::size_t pc) const;
    bool failed(std::int64_t id, std::size_t pc) const;
    bool error_of(std::int64_t id, task_error_info& out,
                  std::size_t pc) const;
    value result_of(std::int64_t id, std::size_t pc);
    task_stats_snapshot stats() const;

    std::int64_t channel_new(std::size_t capacity, std::size_t pc);
    void channel_send(std::int64_t id, value v, std::size_t pc);
    value channel_recv(std::int64_t id, std::size_t pc);
    bool channel_try_send(std::int64_t id, value v, std::size_t pc);
    bool channel_try_recv(std::int64_t id, value& out, std::size_t pc);
    void channel_close(std::int64_t id, std::size_t pc);
    bool channel_closed(std::int64_t id, std::size_t pc) const;
    std::size_t channel_len(std::int64_t id, std::size_t pc) const;
    std::size_t channel_capacity(std::int64_t id, std::size_t pc) const;
    channel_info channel_description(std::int64_t id, std::size_t pc) const;

private:
    void schedule();
    // index into tasks_ of the next runnable task, or -1 when none is ready
    std::int64_t pick_next();
    // makes every sleeper whose deadline has passed runnable. when a sleeper is
    // left and nothing else can run, this waits for the nearest deadline.
    bool service_sleepers();

    task_record* current_task();
    const task_record* current_task() const;
    // the machine of the task that is running right now, or the entry machine
    // when task zero is current
    vm& current_machine();
    task_record* lookup(std::int64_t id, std::size_t pc);
    const task_record* lookup(std::int64_t id, std::size_t pc) const;
    channel_record* channel_lookup(std::int64_t id, std::size_t pc);
    const channel_record* channel_lookup(std::int64_t id,
                                         std::size_t pc) const;

    void run_machine(std::int64_t id);
    void finish_task(task_record& task);
    void wake_task(task_record& task);
    void detach_waiter(task_record& task);
    void reap(task_record& task);
    std::size_t machine_pc() const;
    static const char* state_name(task_state state);

    vm& root_;
    program& program_;
    heap& heap_;
    task_scheduler scheduler_;

    std::vector<std::unique_ptr<task_record>> tasks_;
    std::vector<std::unique_ptr<channel_record>> channels_;

    std::int64_t current_ = -1;
    std::size_t pick_cursor_ = 0;
    std::uint64_t tick_ = 0;
    bool root_done_ = false;
    bool deadlock_ = false;
    bool started_ = false;
    task_stats_snapshot stats_;
};

} // namespace virex
