// time.Timer, time.Ticker, time.After and friends.
//
// go's timers are small handles over a channel that becomes readable once the
// deadline passes. the runtime gives each timer its own short lived thread and
// a generation counter: Reset and Stop bump the generation, so a wakeup from
// an old deadline is discarded instead of delivering a stale tick. the
// channel itself is buffered once, which is also how go avoids blocking the
// timer goroutine when nobody is receiving yet.

#pragma once

namespace gocpp {

struct GoTimerState {
    std::mutex m;
    std::condition_variable cv;
    Chan<GoTime> c;
    std::uint64_t gen = 0;
    bool stopped = false;
    bool fired = false;
    std::int64_t ns = 0;
    std::function<void()> callback;
};

struct GoTimer {
    std::shared_ptr<GoTimerState> st;
};

struct GoTickerState {
    std::mutex m;
    std::condition_variable cv;
    Chan<GoTime> c;
    std::uint64_t gen = 0;
    bool stopped = false;
    std::int64_t ns = 0;
};

struct GoTicker {
    std::shared_ptr<GoTickerState> st;
};

inline void time_timer_run(std::shared_ptr<GoTimerState> state) {
    std::unique_lock<std::mutex> lock(state->m);
    for (;;) {
        if (state->stopped) {
            return;
        }
        const std::uint64_t gen = state->gen;
        const std::int64_t wait_ns = state->ns;
        if (state->cv.wait_for(lock, std::chrono::nanoseconds(wait_ns),
                               [&]() {
                                   return state->stopped
                                       || state->gen != gen;
                               })) {
            if (state->stopped) {
                return;
            }
            continue;
        }
        if (state->stopped || state->gen != gen) {
            continue;
        }
        state->fired = true;
        std::function<void()> cb = state->callback;
        lock.unlock();
        chan_try_send(state->c, time_now());
        if (cb) {
            cb();
        }
        return;
    }
}

inline GoTimer* time_alloc_timer(std::int64_t ns,
                                 std::function<void()> callback) {
    auto state = std::make_shared<GoTimerState>();
    state->c = make_chan<GoTime>(1);
    state->ns = ns;
    state->callback = std::move(callback);
    auto result = new GoTimer();
    result->st = state;
    spawn([state]() { time_timer_run(state); });
    return result;
}

inline GoTimer* time_new_timer(std::int64_t ns) {
    return time_alloc_timer(ns, std::function<void()>());
}

inline GoTimer* time_after_func(std::int64_t ns, std::function<void()> fn) {
    return time_alloc_timer(ns, std::move(fn));
}

inline Chan<GoTime> time_after(std::int64_t ns) {
    return time_new_timer(ns)->st->c;
}

inline Chan<GoTime> timer_c(GoTimer* timer) {
    if (timer == nullptr || !timer->st) {
        panic("time: C called on nil Timer");
    }
    return timer->st->c;
}

inline bool time_timer_stop(GoTimer* timer) {
    if (timer == nullptr || !timer->st) {
        panic("time: Stop called on nil Timer");
    }
    std::lock_guard<std::mutex> lock(timer->st->m);
    if (timer->st->stopped || timer->st->fired) {
        return false;
    }
    timer->st->stopped = true;
    timer->st->gen += 1;
    timer->st->cv.notify_all();
    return true;
}

inline bool time_timer_reset(GoTimer* timer, std::int64_t ns) {
    if (timer == nullptr || !timer->st) {
        panic("time: Reset called on nil Timer");
    }
    auto state = timer->st;
    bool was_active = false;
    bool need_spawn = false;
    {
        std::lock_guard<std::mutex> lock(state->m);
        was_active = !state->stopped && !state->fired;
        need_spawn = state->stopped || state->fired;
        state->stopped = false;
        state->fired = false;
        state->ns = ns;
        state->gen += 1;
    }
    state->cv.notify_all();
    if (need_spawn) {
        spawn([state]() { time_timer_run(state); });
    }
    return was_active;
}

inline GoTicker* time_new_ticker(std::int64_t ns) {
    if (ns <= 0) {
        panic("time: NewTicker called with non-positive interval");
    }
    auto state = std::make_shared<GoTickerState>();
    state->c = make_chan<GoTime>(1);
    state->ns = ns;
    auto result = new GoTicker();
    result->st = state;
    spawn([state]() {
        std::unique_lock<std::mutex> lock(state->m);
        while (!state->stopped) {
            if (state->c.st && state->c.st.use_count() == 1) {
                state->stopped = true;
                return;
            }
            const std::uint64_t gen = state->gen;
            const std::int64_t interval = state->ns;
            if (state->cv.wait_for(lock, std::chrono::nanoseconds(interval),
                                   [&]() {
                                       return state->stopped
                                           || state->gen != gen;
                                   })) {
                if (state->stopped) {
                    return;
                }
                continue;
            }
            if (state->stopped || state->gen != gen) {
                continue;
            }
            lock.unlock();
            chan_try_send(state->c, time_now());
            lock.lock();
        }
    });
    return result;
}

inline Chan<GoTime> ticker_c(GoTicker* ticker) {
    if (ticker == nullptr || !ticker->st) {
        panic("time: C called on nil Ticker");
    }
    return ticker->st->c;
}

inline void time_ticker_stop(GoTicker* ticker) {
    if (ticker == nullptr || !ticker->st) {
        return;
    }
    {
        std::lock_guard<std::mutex> lock(ticker->st->m);
        ticker->st->stopped = true;
        ticker->st->gen += 1;
    }
    ticker->st->cv.notify_all();
}

inline void time_ticker_reset(GoTicker* ticker, std::int64_t ns) {
    if (ticker == nullptr || !ticker->st) {
        panic("time: Reset called on nil Ticker");
    }
    if (ns <= 0) {
        panic("time: Reset called with non-positive interval");
    }
    {
        std::lock_guard<std::mutex> lock(ticker->st->m);
        ticker->st->ns = ns;
        ticker->st->stopped = false;
        ticker->st->gen += 1;
    }
    ticker->st->cv.notify_all();
}

inline Chan<GoTime> time_tick(std::int64_t ns) {
    return ticker_c(time_new_ticker(ns));
}

} // namespace gocpp
