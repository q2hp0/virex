// context.Context, the cancellation tree and its helper constructors.
//
// a Context in this runtime is a small value handle over shared state. child
// contexts register with their parent, so cancelling a parent walks the tree
// and closes every descendant's Done channel. deadlines use one waiting
// thread per context with a condition variable, which lets an explicit cancel
// wake the waiter immediately instead of sleeping out the whole timeout.

#pragma once

namespace gocpp {

// the element of a channel that carries no value. go spells it struct{}.
struct EmptyStruct {};

struct ContextState {
    std::mutex m;
    std::condition_variable cv;
    Chan<EmptyStruct> done;
    Error err;
    std::shared_ptr<ContextState> parent;
    std::vector<std::shared_ptr<ContextState>> children;
    std::vector<std::pair<Any, Any>> values;
    std::vector<std::pair<std::shared_ptr<bool>, std::function<void()>>>
        after_funcs;
    GoTime deadline;
    bool has_deadline = false;
    bool canceled = false;
    std::string name = "context.Background";
};

struct Context {
    std::shared_ptr<ContextState> st;
};

inline Error context_canceled() {
    static Error value = new_error("context canceled");
    return value;
}

inline Error context_deadline_exceeded() {
    static Error value = new_error("context deadline exceeded");
    return value;
}

inline Context context_alloc(std::string name,
                             std::shared_ptr<ContextState> parent,
                             bool with_done) {
    auto state = std::make_shared<ContextState>();
    state->name = std::move(name);
    state->parent = std::move(parent);
    if (with_done) {
        state->done = make_chan<EmptyStruct>(0);
    }
    Context ctx;
    ctx.st = state;
    return ctx;
}

inline void context_cancel_state(std::shared_ptr<ContextState> state,
                                 Error cause) {
    if (!state) {
        return;
    }
    std::vector<std::shared_ptr<ContextState>> children;
    std::vector<std::function<void()>> callbacks;
    {
        std::lock_guard<std::mutex> lock(state->m);
        if (state->canceled) {
            return;
        }
        state->canceled = true;
        state->err = std::move(cause);
        if (state->done.st) {
            chan_close(state->done);
        }
        children = state->children;
        for (const auto& entry : state->after_funcs) {
            if (*entry.first) {
                callbacks.push_back(entry.second);
            }
        }
    }
    for (const auto& fn : callbacks) {
        fn();
    }
    for (const auto& child : children) {
        context_cancel_state(child, state->err);
    }
}

inline void context_attach(std::shared_ptr<ContextState> parent,
                           std::shared_ptr<ContextState> child) {
    if (!parent) {
        return;
    }
    bool already = false;
    {
        std::lock_guard<std::mutex> lock(parent->m);
        parent->children.push_back(child);
        already = parent->canceled;
    }
    if (already) {
        context_cancel_state(child, parent->err);
    }
}

inline void context_start_deadline(std::shared_ptr<ContextState> state,
                                   const GoTime& deadline) {
    spawn([state, deadline]() {
        std::unique_lock<std::mutex> lock(state->m);
        while (!state->canceled) {
            const std::int64_t remaining = time_until(deadline);
            if (remaining <= 0) {
                break;
            }
            state->cv.wait_for(lock, std::chrono::nanoseconds(remaining));
        }
        const bool canceled = state->canceled;
        lock.unlock();
        if (!canceled) {
            context_cancel_state(state, context_deadline_exceeded());
        }
    });
}

inline Context context_background() {
    return context_alloc("context.Background", nullptr, false);
}

inline Context context_todo() {
    return context_alloc("context.TODO", nullptr, false);
}

inline std::tuple<Context, std::function<void()>> context_with_cancel(
    Context parent) {
    if (!parent.st) {
        panic("context: WithCancel called with nil parent Context");
    }
    Context child = context_alloc("context.WithCancel", parent.st, true);
    context_attach(parent.st, child.st);
    std::weak_ptr<ContextState> weak = child.st;
    std::function<void()> cancel = [weak]() {
        if (auto state = weak.lock()) {
            context_cancel_state(state, context_canceled());
        }
    };
    return std::make_tuple(child, cancel);
}

inline std::tuple<Context, std::function<void(Error)>>
context_with_cancel_cause(Context parent) {
    if (!parent.st) {
        panic("context: WithCancelCause called with nil parent Context");
    }
    Context child = context_alloc("context.WithCancelCause", parent.st, true);
    context_attach(parent.st, child.st);
    std::weak_ptr<ContextState> weak = child.st;
    std::function<void(Error)> cancel = [weak](Error err) {
        if (auto state = weak.lock()) {
            if (err.is_nil()) {
                err = context_canceled();
            }
            context_cancel_state(state, err);
        }
    };
    return std::make_tuple(child, cancel);
}

inline std::tuple<Context, std::function<void()>> context_with_deadline(
    Context parent, GoTime deadline) {
    if (!parent.st) {
        panic("context: WithDeadline called with nil parent Context");
    }
    Context child = context_alloc("context.WithDeadline", parent.st, true);
    {
        std::lock_guard<std::mutex> lock(parent.st->m);
        if (parent.st->has_deadline
            && time_before(parent.st->deadline, deadline)) {
            deadline = parent.st->deadline;
            child.st->name = "context.WithDeadline";
        }
    }
    child.st->deadline = deadline;
    child.st->has_deadline = true;
    context_attach(parent.st, child.st);
    context_start_deadline(child.st, deadline);
    std::weak_ptr<ContextState> weak = child.st;
    std::function<void()> cancel = [weak]() {
        if (auto state = weak.lock()) {
            context_cancel_state(state, context_canceled());
        }
    };
    return std::make_tuple(child, cancel);
}

inline std::tuple<Context, std::function<void()>> context_with_timeout(
    Context parent, std::int64_t ns) {
    auto result = context_with_deadline(parent, time_add(time_now(), ns));
    std::get<0>(result).st->name = "context.WithTimeout";
    return result;
}

inline Context context_with_value(Context parent, Any key, Any value) {
    if (!parent.st) {
        panic("context: WithValue called with nil parent Context");
    }
    if (key.is_nil()) {
        panic("context: WithValue called with nil key");
    }
    Context child = context_alloc("context.WithValue", parent.st, false);
    child.st->values.push_back(std::make_pair(key, value));
    return child;
}

inline Context context_without_cancel(Context parent) {
    if (!parent.st) {
        panic("context: WithoutCancel called with nil parent Context");
    }
    Context child = context_alloc("context.WithoutCancel", nullptr, false);
    {
        std::lock_guard<std::mutex> lock(parent.st->m);
        child.st->values = parent.st->values;
    }
    return child;
}

inline std::tuple<GoTime, bool> context_deadline(Context ctx) {
    if (!ctx.st) {
        panic("context: Deadline called on nil Context");
    }
    std::lock_guard<std::mutex> lock(ctx.st->m);
    return std::make_tuple(ctx.st->deadline, ctx.st->has_deadline);
}

inline Chan<EmptyStruct> context_done(Context ctx) {
    if (!ctx.st) {
        panic("context: Done called on nil Context");
    }
    return ctx.st->done;
}

inline Error context_err(Context ctx) {
    if (!ctx.st) {
        panic("context: Err called on nil Context");
    }
    std::lock_guard<std::mutex> lock(ctx.st->m);
    return ctx.st->err;
}

inline Any context_value(Context ctx, Any key) {
    if (!ctx.st) {
        panic("context: Value called on nil Context");
    }
    std::shared_ptr<ContextState> cur = ctx.st;
    while (cur) {
        std::vector<std::pair<Any, Any>> values;
        {
            std::lock_guard<std::mutex> lock(cur->m);
            values = cur->values;
        }
        for (const auto& entry : values) {
            if (entry.first == key) {
                return entry.second;
            }
        }
        cur = cur->parent;
    }
    return Any();
}

inline std::string context_string(Context ctx) {
    if (!ctx.st) {
        return "<nil>";
    }
    std::lock_guard<std::mutex> lock(ctx.st->m);
    return ctx.st->name;
}

inline std::function<void()> context_after_func(Context ctx,
                                                std::function<void()> fn) {
    if (!ctx.st) {
        panic("context: AfterFunc called with nil Context");
    }
    auto active = std::make_shared<bool>(true);
    {
        std::lock_guard<std::mutex> lock(ctx.st->m);
        if (ctx.st->canceled) {
            *active = false;
        } else {
            ctx.st->after_funcs.push_back(std::make_pair(active, fn));
            return [active]() {
                *active = false;
            };
        }
    }
    fn();
    return []() {};
}

inline Error context_cause(Error err) {
    if (err.is_nil()) {
        return Error();
    }
    if (errors_is(err, context_canceled())) {
        return context_canceled();
    }
    if (errors_is(err, context_deadline_exceeded())) {
        return context_deadline_exceeded();
    }
    if (!err.multi && err.causes.size() == 1) {
        return context_cause(*err.causes[0]);
    }
    return err;
}

} // namespace gocpp
