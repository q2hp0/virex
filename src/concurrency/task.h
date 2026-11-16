#pragma once

#include "common/value.h"
#include "concurrency/task_scheduler.h"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <vector>

namespace virex {

class vm;

// where a task is in the scheduler. a task spends most of its life runnable or
// blocked; finished is terminal and only a join or a query looks at it again.
enum class task_state : std::uint8_t {
    runnable,
    running,
    blocked,
    sleeping,
    finished,
};

enum class task_wait : std::uint8_t {
    none,
    channel,
    join,
};

// one unit of cooperative work. the record outlives the machine and the fiber:
// after a join the heavy parts are released and only the outcome, the name and
// the counters stay behind for later queries.
struct task_record {
    task_record();
    ~task_record();

    task_record(const task_record&) = delete;
    task_record& operator=(const task_record&) = delete;

    std::int64_t id = 0;
    std::string name;
    task_state state = task_state::runnable;
    bool root = false;

    std::unique_ptr<vm> machine;
    std::unique_ptr<fiber_context> fiber;

    value result = null_value;
    bool failed = false;
    bool fatal = false;
    std::string error_message;
    std::string error_kind;
    std::string error_name;
    int error_code = 0;
    std::size_t error_pc = 0;

    bool joined = false;
    bool reaped = false;

    std::uint64_t spawn_tick = 0;
    std::uint64_t finish_tick = 0;
    std::uint64_t switches = 0;

    task_wait waiting = task_wait::none;
    std::int64_t wait_channel = -1;
    bool wait_send = false;
    std::int64_t wait_target = -1;
    value send_value = null_value;
    value recv_value = null_value;
    bool send_done = false;
    bool recv_done = false;

    bool cancel_requested = false;
    std::chrono::steady_clock::time_point wake_at{};

    // tasks that called join and are waiting for this one to finish
    std::vector<std::int64_t> join_waiters;
};

// a channel keeps messages in arrival order. senders and receivers that cannot
// make progress wait in these queues and are woken one at a time so a single
// value cannot be handed to two of them.
struct channel_record {
    std::int64_t id = 0;
    std::size_t capacity = 0;
    std::deque<value> buffer;
    bool closed = false;
    std::vector<std::int64_t> send_waiters;
    std::vector<std::int64_t> recv_waiters;
    std::uint64_t sent = 0;
    std::uint64_t received = 0;
};

struct task_error_info {
    std::string message;
    std::string kind;
    std::string name;
    int code = 0;
    std::size_t pc = 0;
    bool fatal = false;
};

struct task_stats_snapshot {
    std::uint64_t spawned = 0;
    std::uint64_t completed = 0;
    std::uint64_t failed = 0;
    std::uint64_t cancelled = 0;
    std::uint64_t yields = 0;
    std::uint64_t switches = 0;
    std::uint64_t channels = 0;
    std::uint64_t sends = 0;
    std::uint64_t receives = 0;
    std::int64_t current = -1;
    std::size_t live = 0;
    std::size_t total = 0;
};

struct channel_info {
    std::size_t capacity = 0;
    std::size_t length = 0;
    bool closed = false;
    std::size_t senders = 0;
    std::size_t receivers = 0;
    std::uint64_t sent = 0;
    std::uint64_t received = 0;
};

} // namespace virex
