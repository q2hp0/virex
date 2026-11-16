#include "concurrency/task_runtime.h"

#include "bytecode/program.h"
#include "common/error.h"
#include "gc/heap/heap.h"
#include "interpreter/vm.h"

#include <algorithm>
#include <chrono>
#include <string>
#include <thread>
#include <utility>

namespace virex {

namespace {

constexpr std::size_t channel_capacity_limit = 1'000'000;

[[noreturn]] void fail_handle(std::int64_t id, std::size_t pc,
                              const char* what) {
    throw vm_error(std::string("unknown ") + what + " handle: " +
                       std::to_string(id),
                   pc, "handle", what);
}

} // namespace

task_record::task_record() = default;
task_record::~task_record() = default;

task_runtime::task_runtime(vm& root)
    : root_(root), program_(root.code()), heap_(root.gc_heap()) {
    // a task stack and a channel buffer are roots that no instruction will
    // revisit while another task runs, so the heap has to ask us about them on
    // every collection.
    heap_.add_root_marker(this, [this](heap& h) {
        for (const auto& channel : channels_) {
            if (channel == nullptr) {
                continue;
            }
            for (value v : channel->buffer) {
                h.mark_value(v);
            }
        }
        for (const auto& task : tasks_) {
            if (task == nullptr) {
                continue;
            }
            h.mark_value(task->result);
            h.mark_value(task->send_value);
            h.mark_value(task->recv_value);
        }
    });
}

task_runtime::~task_runtime() {
    // child machines unregister their own stacks while these records die. the
    // runtime marker goes first so it cannot walk a half destroyed task list.
    heap_.remove_root_marker(this);
}

const char* task_runtime::state_name(task_state state) {
    switch (state) {
    case task_state::runnable:
        return "runnable";
    case task_state::running:
        return "running";
    case task_state::blocked:
        return "blocked";
    case task_state::sleeping:
        return "sleeping";
    case task_state::finished:
        return "finished";
    }
    return "unknown";
}

task_record* task_runtime::current_task() {
    if (current_ < 0 ||
        static_cast<std::size_t>(current_) >= tasks_.size()) {
        return nullptr;
    }
    return tasks_[static_cast<std::size_t>(current_)].get();
}

const task_record* task_runtime::current_task() const {
    if (current_ < 0 ||
        static_cast<std::size_t>(current_) >= tasks_.size()) {
        return nullptr;
    }
    return tasks_[static_cast<std::size_t>(current_)].get();
}

vm& task_runtime::current_machine() {
    task_record* task = current_task();
    if (task != nullptr && task->machine != nullptr) {
        return *task->machine;
    }
    return root_;
}

std::size_t task_runtime::machine_pc() const {
    const task_record* task = current_task();
    if (task != nullptr && task->machine != nullptr) {
        return task->machine->pc();
    }
    return root_.pc();
}

task_record* task_runtime::lookup(std::int64_t id, std::size_t pc) {
    if (id < 0 || static_cast<std::size_t>(id) >= tasks_.size() ||
        tasks_[static_cast<std::size_t>(id)] == nullptr) {
        fail_handle(id, pc, "task");
    }
    return tasks_[static_cast<std::size_t>(id)].get();
}

const task_record* task_runtime::lookup(std::int64_t id,
                                        std::size_t pc) const {
    if (id < 0 || static_cast<std::size_t>(id) >= tasks_.size() ||
        tasks_[static_cast<std::size_t>(id)] == nullptr) {
        fail_handle(id, pc, "task");
    }
    return tasks_[static_cast<std::size_t>(id)].get();
}

channel_record* task_runtime::channel_lookup(std::int64_t id,
                                             std::size_t pc) {
    if (id < 0 || static_cast<std::size_t>(id) >= channels_.size() ||
        channels_[static_cast<std::size_t>(id)] == nullptr) {
        fail_handle(id, pc, "channel");
    }
    return channels_[static_cast<std::size_t>(id)].get();
}

const channel_record* task_runtime::channel_lookup(std::int64_t id,
                                                   std::size_t pc) const {
    if (id < 0 || static_cast<std::size_t>(id) >= channels_.size() ||
        channels_[static_cast<std::size_t>(id)] == nullptr) {
        fail_handle(id, pc, "channel");
    }
    return channels_[static_cast<std::size_t>(id)].get();
}

void task_runtime::wake_task(task_record& task) {
    // a wake never hands a value out. the value already sits in the task record
    // and the channel loop reads it after the task runs again.
    task.state = task_state::runnable;
    task.waiting = task_wait::none;
    task.wait_channel = -1;
    task.wait_target = -1;
    task.wait_send = false;
}

void task_runtime::detach_waiter(task_record& task) {
    if (task.waiting == task_wait::channel && task.wait_channel >= 0 &&
        static_cast<std::size_t>(task.wait_channel) < channels_.size()) {
        channel_record* channel =
            channels_[static_cast<std::size_t>(task.wait_channel)].get();
        if (channel != nullptr) {
            auto drop = [&task](std::vector<std::int64_t>& queue) {
                queue.erase(
                    std::remove(queue.begin(), queue.end(), task.id),
                    queue.end());
            };
            drop(channel->send_waiters);
            drop(channel->recv_waiters);
        }
    } else if (task.waiting == task_wait::join && task.wait_target >= 0 &&
               static_cast<std::size_t>(task.wait_target) < tasks_.size()) {
        task_record* target =
            tasks_[static_cast<std::size_t>(task.wait_target)].get();
        if (target != nullptr) {
            auto& queue = target->join_waiters;
            queue.erase(std::remove(queue.begin(), queue.end(), task.id),
                        queue.end());
        }
    }
    task.waiting = task_wait::none;
    task.wait_channel = -1;
    task.wait_target = -1;
    task.wait_send = false;
}

void task_runtime::reap(task_record& task) {
    if (task.reaped) {
        return;
    }
    task.reaped = true;
    // the heavy state is gone, the outcome stays. a second join still reaches
    // the result and the state query keeps working.
    task.machine.reset();
    task.fiber.reset();
}

void task_runtime::finish_task(task_record& task) {
    task.state = task_state::finished;
    task.finish_tick = ++tick_;
    ++stats_.completed;
    if (task.failed) {
        ++stats_.failed;
    }
    for (std::int64_t waiter_id : task.join_waiters) {
        if (waiter_id < 0 ||
            static_cast<std::size_t>(waiter_id) >= tasks_.size()) {
            continue;
        }
        task_record* waiter =
            tasks_[static_cast<std::size_t>(waiter_id)].get();
        if (waiter != nullptr && waiter->state == task_state::blocked &&
            waiter->waiting == task_wait::join &&
            waiter->wait_target == task.id) {
            wake_task(*waiter);
        }
    }
    task.join_waiters.clear();
    if (task.root) {
        root_done_ = true;
    }
}

void task_runtime::run_machine(std::int64_t id) {
    task_record* task = tasks_[static_cast<std::size_t>(id)].get();
    vm* machine = task->root ? &root_ : task->machine.get();
    if (machine == nullptr) {
        task->failed = true;
        task->error_message = "task has no machine";
        task->error_kind = "internal";
        task->error_name = "runtime";
        finish_task(*task);
        return;
    }
    try {
        task->result = machine->execute();
    } catch (const fatal_error& e) {
        task->failed = true;
        task->fatal = true;
        task->error_message = e.what();
        task->error_kind = e.kind;
        task->error_name = e.name;
        task->error_code = e.code;
        task->error_pc = e.pc;
    } catch (const vm_error& e) {
        task->failed = true;
        task->error_message = e.what();
        task->error_kind = e.kind;
        task->error_name = e.name;
        task->error_code = e.code;
        task->error_pc = e.pc;
    } catch (const std::exception& e) {
        task->failed = true;
        task->error_message = e.what();
        task->error_kind = "task";
        task->error_name = "runtime";
        task->error_code = 0;
    }
    finish_task(*task);
}

value task_runtime::run_root(vm& machine) {
    if (started_) {
        throw fatal_error("task runtime already started", 0);
    }
    started_ = true;

    auto root = std::make_unique<task_record>();
    root->id = 0;
    root->root = true;
    root->name = "main";
    root->state = task_state::runnable;
    root->spawn_tick = 0;
    vm_options options = machine.options();
    const std::size_t root_stack = options.root_stack_bytes > options.task_stack_bytes
                                        ? options.root_stack_bytes
                                        : options.task_stack_bytes;
    root->fiber = scheduler_.create(root_stack,
                                    [this]() { run_machine(0); });
    tasks_.push_back(std::move(root));

    // the loop owns its own stack. run_loop only returns when the loop body
    // decides no more work can make progress, which happens after the entry
    // task has finished or a deadlock was raised on the entry stack.
    scheduler_.bind_loop([this]() { schedule(); });
    scheduler_.run_loop();

    const task_record& record = *tasks_.front();
    if (record.failed) {
        if (record.fatal) {
            throw fatal_error(record.error_message, record.error_pc,
                              record.error_code);
        }
        // the error already passed through the entry machine, so it is final:
        // a second formatting pass would wrap it in another error object.
        throw vm_error(record.error_message, record.error_pc,
                       record.error_kind, record.error_name, record.error_code,
                       true);
    }
    return record.result;
}

std::int64_t task_runtime::pick_next() {
    const std::size_t count = tasks_.size();
    if (count == 0) {
        return -1;
    }
    for (std::size_t i = 0; i < count; ++i) {
        const std::size_t at = (pick_cursor_ + i) % count;
        const task_record* task = tasks_[at].get();
        if (task != nullptr && task->state == task_state::runnable) {
            return static_cast<std::int64_t>(at);
        }
    }
    return -1;
}

bool task_runtime::service_sleepers() {
    using clock = std::chrono::steady_clock;
    clock::time_point now = clock::now();
    clock::time_point earliest = clock::time_point::max();
    bool sleeping = false;
    bool woke = false;
    for (const auto& task : tasks_) {
        if (task == nullptr || task->state != task_state::sleeping) {
            continue;
        }
        sleeping = true;
        if (task->wake_at <= now) {
            task->state = task_state::runnable;
            woke = true;
        } else if (task->wake_at < earliest) {
            earliest = task->wake_at;
        }
    }
    if (!sleeping) {
        return false;
    }
    if (!woke) {
        // nothing else can run, so the honest thing is to wait for the nearest
        // deadline instead of spinning and counting it as a deadlock
        std::this_thread::sleep_until(earliest);
        now = clock::now();
        for (const auto& task : tasks_) {
            if (task != nullptr && task->state == task_state::sleeping &&
                task->wake_at <= now) {
                task->state = task_state::runnable;
            }
        }
    }
    return true;
}

void task_runtime::schedule() {
    while (!root_done_) {
        const std::int64_t id = pick_next();
        if (id < 0) {
            if (service_sleepers()) {
                continue;
            }
            // no runnable task and no timer left. if the entry task is the one
            // that blocked, resume it with the deadlock flag so it can raise
            // the error on its own stack.
            task_record* root = tasks_.front().get();
            if (root != nullptr && root->state == task_state::blocked) {
                deadlock_ = true;
                root->state = task_state::runnable;
                current_ = 0;
                ++stats_.switches;
                scheduler_.resume(root->fiber.get());
                current_ = -1;
                continue;
            }
            break;
        }

        task_record* task = tasks_[static_cast<std::size_t>(id)].get();
        task->state = task_state::running;
        current_ = id;
        ++task->switches;
        ++stats_.switches;
        scheduler_.resume(task->fiber.get());
        current_ = -1;
        // the next pick starts after the task that just ran, so a yield hands
        // the cpu to a peer instead of walking straight back to the same task
        if (!tasks_.empty()) {
            pick_cursor_ = (static_cast<std::size_t>(id) + 1) % tasks_.size();
        }
    }
}

void task_runtime::yield(std::size_t pc) {
    task_record* task = current_task();
    if (task == nullptr) {
        return;
    }
    if (task->cancel_requested) {
        detach_waiter(*task);
        throw vm_error("task cancelled", pc == 0 ? machine_pc() : pc,
                       "cancelled", "task");
    }
    task->state = task_state::runnable;
    ++stats_.yields;
    scheduler_.suspend();
    if (deadlock_) {
        deadlock_ = false;
        task->state = task_state::running;
        throw vm_error("deadlock: all tasks are blocked", machine_pc(),
                       "deadlock", "task", 0, true);
    }
    if (task->cancel_requested) {
        detach_waiter(*task);
        task->state = task_state::running;
        throw vm_error("task cancelled", machine_pc(), "cancelled", "task");
    }
    task->state = task_state::running;
}

void task_runtime::sleep(std::int64_t milliseconds, std::size_t pc) {
    if (milliseconds < 0) {
        throw vm_error("task_sleep expects a non negative duration", pc,
                       "range", "task_sleep");
    }
    if (milliseconds == 0) {
        yield(pc);
        return;
    }
    task_record* task = current_task();
    if (task == nullptr) {
        return;
    }
    if (task->cancel_requested) {
        detach_waiter(*task);
        throw vm_error("task cancelled", pc, "cancelled", "task");
    }
    task->state = task_state::sleeping;
    task->wake_at = std::chrono::steady_clock::now() +
                    std::chrono::milliseconds(milliseconds);
    scheduler_.suspend();
    if (deadlock_) {
        deadlock_ = false;
        task->state = task_state::running;
        throw vm_error("deadlock: all tasks are blocked", machine_pc(),
                       "deadlock", "task", 0, true);
    }
    if (task->cancel_requested) {
        detach_waiter(*task);
        task->state = task_state::running;
        throw vm_error("task cancelled", machine_pc(), "cancelled", "task");
    }
    task->state = task_state::running;
}

void task_runtime::block_current(std::size_t pc) {
    task_record* task = current_task();
    if (task == nullptr) {
        return;
    }
    if (task->cancel_requested) {
        detach_waiter(*task);
        throw vm_error("task cancelled", pc, "cancelled", "task");
    }
    task->state = task_state::blocked;
    scheduler_.suspend();
    if (deadlock_) {
        deadlock_ = false;
        task->state = task_state::running;
        throw vm_error("deadlock: all tasks are blocked", machine_pc(),
                       "deadlock", "task", 0, true);
    }
    if (task->cancel_requested) {
        detach_waiter(*task);
        task->state = task_state::running;
        throw vm_error("task cancelled", machine_pc(), "cancelled", "task");
    }
    task->state = task_state::running;
}

std::int64_t task_runtime::spawn(value callable,
                                 const std::vector<value>& args,
                                 const std::string& name) {
    vm& caller = current_machine();
    const std::int64_t id = static_cast<std::int64_t>(tasks_.size());
    auto task = std::make_unique<task_record>();
    task->id = id;
    task->name = name.empty() ? "task-" + std::to_string(id) : name;
    task->spawn_tick = ++tick_;
    task->state = task_state::runnable;

    vm_options options = caller.options();
    // task machines never own the jit. sharing compiled blocks would require
    // pinning every machine that produced one, and interpreted frames are
    // already the place where cooperative switches are checked.
    options.jit = false;
    options.runtime = this;
    options.globals = caller.shared_globals();
    if (options.yield_interval == 0) {
        options.yield_interval = 256;
    }

    task->machine = std::make_unique<vm>(program_, heap_, options);
    task->machine->start_function(callable, args);
    task->fiber = scheduler_.create(options.task_stack_bytes,
                                    [this, id]() { run_machine(id); });

    tasks_.push_back(std::move(task));
    ++stats_.spawned;
    return id;
}

value task_runtime::join(std::int64_t id, std::size_t pc) {
    task_record* target = lookup(id, pc);
    if (target->root) {
        throw vm_error("task_join cannot wait for the entry task", pc, "task",
                       "task_join");
    }
    task_record* self = current_task();
    if (self == nullptr) {
        throw vm_error("task_join needs a running task", pc, "task",
                       "task_join");
    }
    if (self == target) {
        throw vm_error("task_join cannot wait for itself", pc, "task",
                       "task_join");
    }

    while (target->state != task_state::finished) {
        self->waiting = task_wait::join;
        self->wait_target = id;
        self->state = task_state::blocked;
        target->join_waiters.push_back(self->id);
        block_current(pc);
    }

    target->joined = true;
    reap(*target);
    if (target->fatal) {
        throw fatal_error(target->error_message, pc, target->error_code);
    }
    if (target->failed) {
        throw vm_error("task '" + target->name +
                           "' failed: " + target->error_message,
                       pc, "task", "task_join", target->error_code);
    }
    return target->result;
}

bool task_runtime::cancel(std::int64_t id, std::size_t pc) {
    task_record* task = lookup(id, pc);
    if (task->state == task_state::finished || task->cancel_requested) {
        return false;
    }
    task->cancel_requested = true;
    ++stats_.cancelled;
    if (task != current_task() &&
        (task->state == task_state::blocked ||
         task->state == task_state::sleeping)) {
        // pulling the task out of its wait queue first means a channel cannot
        // hand it a value after the cancellation has been requested
        detach_waiter(*task);
        wake_task(*task);
    }
    return true;
}

std::string task_runtime::state_of(std::int64_t id, std::size_t pc) const {
    return state_name(lookup(id, pc)->state);
}

bool task_runtime::finished(std::int64_t id, std::size_t pc) const {
    return lookup(id, pc)->state == task_state::finished;
}

bool task_runtime::failed(std::int64_t id, std::size_t pc) const {
    return lookup(id, pc)->failed;
}

bool task_runtime::error_of(std::int64_t id, task_error_info& out,
                            std::size_t pc) const {
    const task_record* task = lookup(id, pc);
    if (task->state != task_state::finished || !task->failed) {
        return false;
    }
    out.message = task->error_message;
    out.kind = task->error_kind;
    out.name = task->error_name;
    out.code = task->error_code;
    out.pc = task->error_pc;
    out.fatal = task->fatal;
    return true;
}

value task_runtime::result_of(std::int64_t id, std::size_t pc) {
    task_record* task = lookup(id, pc);
    if (task->state != task_state::finished) {
        throw vm_error("task has not finished", pc, "task", "task_result");
    }
    if (task->fatal) {
        throw fatal_error(task->error_message, pc, task->error_code);
    }
    if (task->failed) {
        throw vm_error("task '" + task->name +
                           "' failed: " + task->error_message,
                       pc, "task", "task_result", task->error_code);
    }
    return task->result;
}

task_stats_snapshot task_runtime::stats() const {
    task_stats_snapshot out = stats_;
    out.current = current_;
    out.total = tasks_.size();
    out.live = 0;
    for (const auto& task : tasks_) {
        if (task != nullptr && task->state != task_state::finished) {
            ++out.live;
        }
    }
    return out;
}

std::int64_t task_runtime::channel_new(std::size_t capacity,
                                       std::size_t pc) {
    if (capacity > channel_capacity_limit) {
        throw vm_error("channel capacity is too large", pc, "range",
                       "channel_new");
    }
    auto channel = std::make_unique<channel_record>();
    channel->id = static_cast<std::int64_t>(channels_.size());
    channel->capacity = capacity;
    const std::int64_t id = channel->id;
    channels_.push_back(std::move(channel));
    ++stats_.channels;
    return id;
}

void task_runtime::channel_send(std::int64_t id, value v, std::size_t pc) {
    task_record* self = current_task();
    if (self == nullptr) {
        throw vm_error("channel_send needs a running task", pc, "task",
                       "channel_send");
    }
    for (;;) {
        if (self->send_done) {
            self->send_done = false;
            self->send_value = null_value;
            self->waiting = task_wait::none;
            self->wait_channel = -1;
            ++stats_.sends;
            return;
        }
        channel_record* channel = channel_lookup(id, pc);
        if (channel->closed) {
            throw vm_error("channel is closed", pc, "channel",
                           "channel_send");
        }

        // a waiting receiver gets the value directly, even on an unbuffered
        // channel, because the sender is already out of runnable work
        if (!channel->recv_waiters.empty()) {
            const std::int64_t waiter_id = channel->recv_waiters.front();
            channel->recv_waiters.erase(channel->recv_waiters.begin());
            task_record* waiter = nullptr;
            if (waiter_id >= 0 &&
                static_cast<std::size_t>(waiter_id) < tasks_.size()) {
                waiter = tasks_[static_cast<std::size_t>(waiter_id)].get();
            }
            if (waiter == nullptr || waiter->state != task_state::blocked ||
                waiter->waiting != task_wait::channel) {
                continue;
            }
            waiter->recv_value = v;
            waiter->recv_done = true;
            wake_task(*waiter);
            ++channel->sent;
            ++stats_.sends;
            return;
        }

        if (channel->capacity > 0 &&
            channel->buffer.size() < channel->capacity) {
            channel->buffer.push_back(v);
            ++channel->sent;
            ++stats_.sends;
            return;
        }

        self->waiting = task_wait::channel;
        self->wait_channel = id;
        self->wait_send = true;
        self->send_value = v;
        self->state = task_state::blocked;
        channel->send_waiters.push_back(self->id);
        block_current(pc);
        // a wake says either "your value was taken" or "the channel closed".
        // the next pass reads send_done or raises the close error.
    }
}

value task_runtime::channel_recv(std::int64_t id, std::size_t pc) {
    task_record* self = current_task();
    if (self == nullptr) {
        throw vm_error("channel_recv needs a running task", pc, "task",
                       "channel_recv");
    }
    for (;;) {
        if (self->recv_done) {
            const value out = self->recv_value;
            self->recv_done = false;
            self->recv_value = null_value;
            self->waiting = task_wait::none;
            self->wait_channel = -1;
            ++stats_.receives;
            return out;
        }
        channel_record* channel = channel_lookup(id, pc);

        if (!channel->buffer.empty()) {
            const value out = channel->buffer.front();
            channel->buffer.pop_front();
            ++channel->received;
            ++stats_.receives;
            // a buffered channel with a blocked sender is refilled right away,
            // otherwise close would leave that sender stranded even though a
            // slot has just opened
            if (!channel->send_waiters.empty()) {
                const std::int64_t waiter_id = channel->send_waiters.front();
                channel->send_waiters.erase(channel->send_waiters.begin());
                task_record* waiter = nullptr;
                if (waiter_id >= 0 &&
                    static_cast<std::size_t>(waiter_id) < tasks_.size()) {
                    waiter =
                        tasks_[static_cast<std::size_t>(waiter_id)].get();
                }
                if (waiter != nullptr &&
                    waiter->state == task_state::blocked &&
                    waiter->waiting == task_wait::channel) {
                    channel->buffer.push_back(waiter->send_value);
                    waiter->send_value = null_value;
                    waiter->send_done = true;
                    wake_task(*waiter);
                }
            }
            return out;
        }

        if (!channel->send_waiters.empty()) {
            const std::int64_t waiter_id = channel->send_waiters.front();
            channel->send_waiters.erase(channel->send_waiters.begin());
            task_record* waiter = nullptr;
            if (waiter_id >= 0 &&
                static_cast<std::size_t>(waiter_id) < tasks_.size()) {
                waiter = tasks_[static_cast<std::size_t>(waiter_id)].get();
            }
            if (waiter == nullptr || waiter->state != task_state::blocked ||
                waiter->waiting != task_wait::channel) {
                continue;
            }
            const value out = waiter->send_value;
            waiter->send_value = null_value;
            waiter->send_done = true;
            wake_task(*waiter);
            ++channel->received;
            ++stats_.receives;
            return out;
        }

        if (channel->closed) {
            throw vm_error("channel is closed", pc, "channel",
                           "channel_recv");
        }

        self->waiting = task_wait::channel;
        self->wait_channel = id;
        self->wait_send = false;
        self->state = task_state::blocked;
        channel->recv_waiters.push_back(self->id);
        block_current(pc);
    }
}

bool task_runtime::channel_try_send(std::int64_t id, value v,
                                    std::size_t pc) {
    channel_record* channel = channel_lookup(id, pc);
    if (channel->closed) {
        throw vm_error("channel is closed", pc, "channel",
                       "channel_try_send");
    }
    if (!channel->recv_waiters.empty()) {
        const std::int64_t waiter_id = channel->recv_waiters.front();
        channel->recv_waiters.erase(channel->recv_waiters.begin());
        task_record* waiter = nullptr;
        if (waiter_id >= 0 &&
            static_cast<std::size_t>(waiter_id) < tasks_.size()) {
            waiter = tasks_[static_cast<std::size_t>(waiter_id)].get();
        }
        if (waiter != nullptr && waiter->state == task_state::blocked &&
            waiter->waiting == task_wait::channel) {
            waiter->recv_value = v;
            waiter->recv_done = true;
            wake_task(*waiter);
            ++channel->sent;
            ++stats_.sends;
            return true;
        }
    }
    if (channel->capacity > 0 &&
        channel->buffer.size() < channel->capacity) {
        channel->buffer.push_back(v);
        ++channel->sent;
        ++stats_.sends;
        return true;
    }
    return false;
}

bool task_runtime::channel_try_recv(std::int64_t id, value& out,
                                    std::size_t pc) {
    channel_record* channel = channel_lookup(id, pc);
    if (!channel->buffer.empty()) {
        out = channel->buffer.front();
        channel->buffer.pop_front();
        ++channel->received;
        ++stats_.receives;
        if (!channel->send_waiters.empty()) {
            const std::int64_t waiter_id = channel->send_waiters.front();
            channel->send_waiters.erase(channel->send_waiters.begin());
            task_record* waiter = nullptr;
            if (waiter_id >= 0 &&
                static_cast<std::size_t>(waiter_id) < tasks_.size()) {
                waiter = tasks_[static_cast<std::size_t>(waiter_id)].get();
            }
            if (waiter != nullptr && waiter->state == task_state::blocked &&
                waiter->waiting == task_wait::channel) {
                channel->buffer.push_back(waiter->send_value);
                waiter->send_value = null_value;
                waiter->send_done = true;
                wake_task(*waiter);
            }
        }
        return true;
    }
    if (!channel->send_waiters.empty()) {
        const std::int64_t waiter_id = channel->send_waiters.front();
        channel->send_waiters.erase(channel->send_waiters.begin());
        task_record* waiter = nullptr;
        if (waiter_id >= 0 &&
            static_cast<std::size_t>(waiter_id) < tasks_.size()) {
            waiter = tasks_[static_cast<std::size_t>(waiter_id)].get();
        }
        if (waiter != nullptr && waiter->state == task_state::blocked &&
            waiter->waiting == task_wait::channel) {
            out = waiter->send_value;
            waiter->send_value = null_value;
            waiter->send_done = true;
            wake_task(*waiter);
            ++channel->received;
            ++stats_.receives;
            return true;
        }
    }
    return false;
}

void task_runtime::channel_close(std::int64_t id, std::size_t pc) {
    channel_record* channel = channel_lookup(id, pc);
    if (channel->closed) {
        return;
    }
    channel->closed = true;

    std::vector<std::int64_t> senders;
    senders.swap(channel->send_waiters);
    for (std::int64_t waiter_id : senders) {
        if (waiter_id < 0 ||
            static_cast<std::size_t>(waiter_id) >= tasks_.size()) {
            continue;
        }
        task_record* waiter =
            tasks_[static_cast<std::size_t>(waiter_id)].get();
        if (waiter != nullptr && waiter->state == task_state::blocked &&
            waiter->waiting == task_wait::channel &&
            waiter->wait_channel == id) {
            wake_task(*waiter);
        }
    }

    std::vector<std::int64_t> receivers;
    receivers.swap(channel->recv_waiters);
    for (std::int64_t waiter_id : receivers) {
        if (waiter_id < 0 ||
            static_cast<std::size_t>(waiter_id) >= tasks_.size()) {
            continue;
        }
        task_record* waiter =
            tasks_[static_cast<std::size_t>(waiter_id)].get();
        if (waiter != nullptr && waiter->state == task_state::blocked &&
            waiter->waiting == task_wait::channel &&
            waiter->wait_channel == id) {
            wake_task(*waiter);
        }
    }
}

bool task_runtime::channel_closed(std::int64_t id, std::size_t pc) const {
    return channel_lookup(id, pc)->closed;
}

std::size_t task_runtime::channel_len(std::int64_t id,
                                      std::size_t pc) const {
    return channel_lookup(id, pc)->buffer.size();
}

std::size_t task_runtime::channel_capacity(std::int64_t id,
                                           std::size_t pc) const {
    return channel_lookup(id, pc)->capacity;
}

channel_info task_runtime::channel_description(std::int64_t id,
                                               std::size_t pc) const {
    const channel_record* channel = channel_lookup(id, pc);
    channel_info out;
    out.capacity = channel->capacity;
    out.length = channel->buffer.size();
    out.closed = channel->closed;
    out.senders = channel->send_waiters.size();
    out.receivers = channel->recv_waiters.size();
    out.sent = channel->sent;
    out.received = channel->received;
    return out;
}

} // namespace virex
