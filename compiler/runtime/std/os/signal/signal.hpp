#ifndef GOCPP_STD_OS_SIGNAL_SIGNAL_HPP
#define GOCPP_STD_OS_SIGNAL_SIGNAL_HPP

// os/signal: an async-signal-safe self-pipe dispatcher.
//
// a POSIX signal handler may only perform async-signal-safe operations, so the
// handler here does exactly one thing: write the signal number to a pipe. a
// normal thread reads that pipe and delivers the signal to registered go
// channels. no allocation, locking, mutex operation, or c++ object lifetime
// work happens inside the handler.


#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <thread>
#include <unistd.h>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace gocpp {

// os.Signal and syscall.Signal are one runtime type. the value keeps the
// signal number, and the Stringer text matches the names go prints.
struct GoSignal {
    std::int32_t v = 0;
};

inline bool operator==(GoSignal a, GoSignal b) { return a.v == b.v; }
inline bool operator!=(GoSignal a, GoSignal b) { return a.v != b.v; }

inline const char* signal_name(std::int32_t sig) {
    switch (sig) {
    case SIGHUP: return "hangup";
    case SIGINT: return "interrupt";
    case SIGQUIT: return "quit";
    case SIGILL: return "illegal instruction";
    case SIGABRT: return "aborted";
    case SIGFPE: return "floating point exception";
    case SIGKILL: return "killed";
    case SIGSEGV: return "segmentation fault";
    case SIGPIPE: return "broken pipe";
    case SIGALRM: return "alarm clock";
    case SIGTERM: return "terminated";
    case SIGUSR1: return "user defined signal 1";
    case SIGUSR2: return "user defined signal 2";
    case SIGCHLD: return "child exited";
    case SIGCONT: return "continued";
    case SIGSTOP: return "stopped (signal)";
    case SIGTSTP: return "stopped";
    case SIGTTIN: return "stopped (tty input)";
    case SIGTTOU: return "stopped (tty output)";
    case SIGURG: return "urgent I/O condition";
    case SIGXCPU: return "CPU time limit exceeded";
    case SIGXFSZ: return "file size limit exceeded";
    case SIGVTALRM: return "virtual timer expired";
    case SIGPROF: return "profiling timer expired";
    case SIGWINCH: return "window changed";
    case SIGIO: return "I/O possible";
    default: return "signal";
    }
}

inline std::string go_signal_string(GoSignal sig) {
    return signal_name(sig.v);
}

inline std::string virex_go_string(GoSignal sig) {
    return go_signal_string(sig);
}

inline std::ostream& operator<<(std::ostream& out, GoSignal sig) {
    out << go_signal_string(sig);
    return out;
}

inline GoSignal go_signal_interrupt() { return GoSignal{SIGINT}; }
inline GoSignal go_signal_abrt() { return GoSignal{SIGABRT}; }
inline GoSignal go_signal_terminated() { return GoSignal{SIGTERM}; }
inline GoSignal go_signal_hangup() { return GoSignal{SIGHUP}; }
inline GoSignal go_signal_quit() { return GoSignal{SIGQUIT}; }
inline GoSignal go_signal_usr1() { return GoSignal{SIGUSR1}; }
inline GoSignal go_signal_usr2() { return GoSignal{SIGUSR2}; }
inline GoSignal go_signal_pipe() { return GoSignal{SIGPIPE}; }
inline GoSignal go_signal_alrm() { return GoSignal{SIGALRM}; }
inline GoSignal go_signal_chld() { return GoSignal{SIGCHLD}; }
inline GoSignal go_signal_cont() { return GoSignal{SIGCONT}; }
inline GoSignal go_signal_tstp() { return GoSignal{SIGTSTP}; }
inline GoSignal go_signal_ttin() { return GoSignal{SIGTTIN}; }
inline GoSignal go_signal_ttou() { return GoSignal{SIGTTOU}; }
inline GoSignal go_signal_urg() { return GoSignal{SIGURG}; }
inline GoSignal go_signal_winchn() { return GoSignal{SIGWINCH}; }
inline GoSignal go_signal_xcpu() { return GoSignal{SIGXCPU}; }
inline GoSignal go_signal_xfsz() { return GoSignal{SIGXFSZ}; }
inline GoSignal go_signal_vtalrm() { return GoSignal{SIGVTALRM}; }
inline GoSignal go_signal_prof() { return GoSignal{SIGPROF}; }
inline GoSignal go_signal_io() { return GoSignal{SIGIO}; }

// the file descriptor is sig_atomic_t so the handler can read it without a
// lock. it is only written before the dispatcher thread starts.
inline volatile sig_atomic_t signal_write_fd = -1;

extern "C" inline void go_signal_handler(int sig) {
    const int saved_errno = errno;
    const int fd = static_cast<int>(signal_write_fd);
    if (fd >= 0) {
        const unsigned char byte = static_cast<unsigned char>(sig);
        // nonblocking write: if the pipe is full a later signal still wakes
        // the dispatcher, so dropping this byte does not lose notification.
        (void)::write(fd, &byte, 1);
    }
    errno = saved_errno;
}

struct SignalRegistry {
    std::mutex m;
    int read_fd = -1;
    int write_fd = -1;
    bool started = false;
    // key 0 means "all signals", matching Notify(c) with no signal list.
    std::unordered_map<int, std::vector<Chan<GoSignal>>> watchers;
    std::unordered_set<int> ignored;
};

inline SignalRegistry& signal_registry() {
    static SignalRegistry* registry = new SignalRegistry();
    return *registry;
}

inline const std::vector<int>& signal_supported() {
    static const std::vector<int> signals = {
        SIGHUP, SIGINT, SIGQUIT, SIGABRT, SIGTERM, SIGTSTP, SIGTTIN, SIGTTOU,
        SIGUSR1, SIGUSR2, SIGPIPE, SIGALRM, SIGCHLD, SIGCONT, SIGURG,
        SIGXCPU, SIGXFSZ, SIGVTALRM, SIGPROF, SIGWINCH, SIGIO
    };
    return signals;
}

inline void signal_set_handler(int sig) {
    struct sigaction action {};
    action.sa_handler = go_signal_handler;
    sigemptyset(&action.sa_mask);
    action.sa_flags = SA_RESTART;
    (void)::sigaction(sig, &action, nullptr);
}

inline void signal_clear_handler(int sig, bool ignored) {
    struct sigaction action {};
    action.sa_handler = ignored ? SIG_IGN : SIG_DFL;
    sigemptyset(&action.sa_mask);
    action.sa_flags = SA_RESTART;
    (void)::sigaction(sig, &action, nullptr);
}

inline void signal_dispatch_loop() {
    unsigned char bytes[256];
    for (;;) {
        const ssize_t n = ::read(signal_registry().read_fd, bytes,
                                 sizeof(bytes));
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return;
        }
        if (n == 0) {
            return;
        }
        auto& registry = signal_registry();
        std::lock_guard<std::mutex> lock(registry.m);
        for (ssize_t i = 0; i < n; ++i) {
            const int sig = static_cast<int>(bytes[i]);
            const GoSignal value{sig};
            auto specific = registry.watchers.find(sig);
            if (specific != registry.watchers.end()) {
                for (const auto& channel : specific->second) {
                    chan_try_send(channel, value);
                }
            }
            auto all = registry.watchers.find(0);
            if (all != registry.watchers.end()) {
                for (const auto& channel : all->second) {
                    chan_try_send(channel, value);
                }
            }
        }
    }
}

inline void signal_start() {
    auto& registry = signal_registry();
    std::lock_guard<std::mutex> lock(registry.m);
    if (registry.started) {
        return;
    }
    int fds[2] = {-1, -1};
#if defined(__linux__) && defined(O_CLOEXEC)
    if (::pipe2(fds, O_CLOEXEC) != 0) {
        panic("signal: cannot create notification pipe");
    }
#else
    if (::pipe(fds) != 0) {
        panic("signal: cannot create notification pipe");
    }
    ::fcntl(fds[0], F_SETFD, FD_CLOEXEC);
    ::fcntl(fds[1], F_SETFD, FD_CLOEXEC);
#endif
    const int flags = ::fcntl(fds[1], F_GETFL, 0);
    if (flags >= 0) {
        (void)::fcntl(fds[1], F_SETFL, flags | O_NONBLOCK);
    }
    registry.read_fd = fds[0];
    registry.write_fd = fds[1];
    signal_write_fd = fds[1];
    registry.started = true;
    std::thread(signal_dispatch_loop).detach();
}

inline bool signal_channel_has(const std::vector<Chan<GoSignal>>& list,
                               const Chan<GoSignal>& channel) {
    for (const auto& entry : list) {
        if (entry == channel) {
            return true;
        }
    }
    return false;
}

inline void signal_notify(Chan<GoSignal> channel,
                          std::vector<GoSignal> signals) {
    signal_start();
    auto& registry = signal_registry();
    std::vector<int> keys;
    {
        std::lock_guard<std::mutex> lock(registry.m);
        if (signals.empty()) {
            keys.push_back(0);
        } else {
            for (const auto& sig : signals) {
                keys.push_back(static_cast<int>(sig.v));
            }
        }
        for (int key : keys) {
            auto& list = registry.watchers[key];
            if (!signal_channel_has(list, channel)) {
                list.push_back(channel);
            }
            registry.ignored.erase(key);
            if (key != 0) {
                signal_set_handler(key);
            }
        }
        if (keys.size() == 1 && keys[0] == 0) {
            for (int sig : signal_supported()) {
                registry.ignored.erase(sig);
                signal_set_handler(sig);
            }
        }
    }
}

inline void signal_stop(Chan<GoSignal> channel) {
    auto& registry = signal_registry();
    std::lock_guard<std::mutex> lock(registry.m);
    for (auto it = registry.watchers.begin(); it != registry.watchers.end();) {
        auto& list = it->second;
        for (auto jt = list.begin(); jt != list.end();) {
            if (*jt == channel) {
                jt = list.erase(jt);
            } else {
                ++jt;
            }
        }
        if (list.empty()) {
            const int key = it->first;
            if (key == 0) {
                for (int sig : signal_supported()) {
                    signal_clear_handler(sig,
                        registry.ignored.count(sig) != 0);
                }
            } else {
                signal_clear_handler(key, registry.ignored.count(key) != 0);
            }
            it = registry.watchers.erase(it);
        } else {
            ++it;
        }
    }
}

inline void signal_ignore(std::vector<GoSignal> signals) {
    auto& registry = signal_registry();
    std::lock_guard<std::mutex> lock(registry.m);
    std::vector<int> keys;
    if (signals.empty()) {
        keys.push_back(0);
    } else {
        for (const auto& sig : signals) {
            keys.push_back(static_cast<int>(sig.v));
        }
    }
    for (int key : keys) {
        registry.watchers.erase(key);
        if (key == 0) {
            for (int sig : signal_supported()) {
                registry.ignored.insert(sig);
                signal_clear_handler(sig, true);
            }
        } else {
            registry.ignored.insert(key);
            signal_clear_handler(key, true);
        }
    }
}

inline void signal_reset(std::vector<GoSignal> signals) {
    auto& registry = signal_registry();
    std::lock_guard<std::mutex> lock(registry.m);
    std::vector<int> keys;
    if (signals.empty()) {
        keys.push_back(0);
    } else {
        for (const auto& sig : signals) {
            keys.push_back(static_cast<int>(sig.v));
        }
    }
    for (int key : keys) {
        registry.watchers.erase(key);
        // Reset undoes Notify, not Ignore. Go keeps reporting an explicitly
        // ignored signal as ignored until the process exits.
        if (key == 0) {
            for (int sig : signal_supported()) {
                signal_clear_handler(sig,
                    registry.ignored.count(sig) != 0);
            }
        } else {
            signal_clear_handler(key, registry.ignored.count(key) != 0);
        }
    }
}

inline bool signal_ignored(GoSignal sig) {
    auto& registry = signal_registry();
    std::lock_guard<std::mutex> lock(registry.m);
    return registry.ignored.count(static_cast<int>(sig.v)) != 0;
}

inline std::tuple<Context, std::function<void()>> signal_notify_context(
    Context parent, std::vector<GoSignal> signals) {
    auto pair = context_with_cancel(parent);
    Context ctx = std::get<0>(pair);
    std::function<void()> cancel = std::get<1>(pair);
    Chan<GoSignal> channel = make_chan<GoSignal>(1);
    signal_notify(channel, signals);
    std::weak_ptr<ContextState> weak = ctx.st;
    spawn([weak, cancel, channel]() {
        for (;;) {
            GoSignal value;
            const int state = chan_try_recv(channel, value);
            if (state == 1) {
                if (auto ctx_state = weak.lock()) {
                    context_cancel_state(ctx_state, context_canceled());
                }
                return;
            }
            if (auto ctx_state = weak.lock()) {
                std::lock_guard<std::mutex> lock(ctx_state->m);
                if (ctx_state->canceled) {
                    return;
                }
            } else {
                return;
            }
            time_sleep(1000000);
        }
    });
    std::function<void()> stop = [channel, cancel]() {
        signal_stop(channel);
        cancel();
    };
    return std::make_tuple(ctx, stop);
}

inline std::int64_t os_get_pid() {
    return static_cast<std::int64_t>(::getpid());
}

inline Error syscall_kill(std::int64_t pid, GoSignal sig) {
    if (::kill(static_cast<pid_t>(pid), static_cast<int>(sig.v)) != 0) {
        return new_sys_error("kill " + std::to_string(pid), errno);
    }
    return Error();
}

} // namespace gocpp

#endif // GOCPP_STD_OS_SIGNAL_SIGNAL_HPP
