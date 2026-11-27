#ifndef GOCPP_STD_OS_EXEC_EXEC_HPP
#define GOCPP_STD_OS_EXEC_EXEC_HPP

// os/exec for c++ emitted by the go to c++ compiler.
//
// go's package starts a child process and wires its three standard streams to
// io.Reader and io.Writer values. the subset has no general interfaces, so a
// stream is carried in an Any and dispatched on its concrete dynamic type when
// the child runs. the host facilities are fork, execve, pipe, and waitpid; no
// shell is involved, matching exec.Command rather than os/exec's shell forms.


#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cerrno>
#include <climits>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <tuple>
#include <vector>

// the process environment, used when exec.Cmd.Env is left nil.
extern char** environ;

namespace gocpp {

// *exec.ExitError keeps the exit status, the go style text, and the captured
// standard error that exec.Cmd.Output attaches.
struct ExecExitError {
    int code = 0;
    std::string text;
    Slice<std::uint8_t> stderr_bytes;
};

// exec.Cmd mirrors the exported fields the subset can represent. the streams
// are Any values because go declares them as io.Reader and io.Writer.
struct OsCmd {
    std::string path;
    Slice<std::string> args;
    std::string dir;
    Slice<std::string> env;
    Any stdin_any;
    Any stdout_any;
    Any stderr_any;
    Error err;

    int pid = -1;
    int status = 0;
    bool started = false;
    bool waited = false;
    bool combine = false;
    bool capture_out = false;
    bool capture_err = false;
    Slice<std::uint8_t> captured_out;
    Slice<std::uint8_t> captured_err;

    int out_fd = -1;
    int err_fd = -1;
    int in_fd = -1;
    std::string stdin_data;
    bool have_stdin_data = false;
};

inline Error exec_already_started() {
    return new_error("exec: already started");
}

inline Error exec_not_started() {
    return new_error("exec: not started");
}

inline Error exec_already_waited() {
    return new_error("exec: Wait was already called");
}

// exec.ErrNotFound keeps a fixed identity so errors.Is works after LookPath
// wraps it in an *exec.Error.
inline Error exec_err_not_found() {
    static Error e = []() {
        Error x;
        x.nil = false;
        x.msg = "executable file not found in $PATH";
        x.ident = -20;
        return x;
    }();
    return e;
}

inline Error exec_err_wait_delay() {
    static Error e = []() {
        Error x;
        x.nil = false;
        x.msg = "exec: WaitDelay expired before I/O complete";
        x.ident = -21;
        return x;
    }();
    return e;
}

// the text go uses for a process killed by a signal. names follow the linux
// spellings that the runtime's own signal list uses.
inline std::string exec_signal_text(int sig) {
    switch (sig) {
    case SIGHUP:
        return "hangup";
    case SIGINT:
        return "interrupt";
    case SIGQUIT:
        return "quit";
    case SIGILL:
        return "illegal instruction";
    case SIGTRAP:
        return "trace/breakpoint trap";
    case SIGABRT:
        return "aborted";
    case SIGBUS:
        return "bus error";
    case SIGFPE:
        return "floating point exception";
    case SIGKILL:
        return "killed";
    case SIGUSR1:
        return "user defined signal 1";
    case SIGSEGV:
        return "segmentation fault";
    case SIGUSR2:
        return "user defined signal 2";
    case SIGPIPE:
        return "broken pipe";
    case SIGALRM:
        return "alarm clock";
    case SIGTERM:
        return "terminated";
    case SIGCHLD:
        return "child exited";
    case SIGCONT:
        return "continued";
    case SIGSTOP:
        return "stopped (signal)";
    case SIGTSTP:
        return "stopped";
    case SIGTTIN:
        return "stopped (tty input)";
    case SIGTTOU:
        return "stopped (tty output)";
    case SIGURG:
        return "urgent I/O condition";
    case SIGXCPU:
        return "CPU time limit exceeded";
    case SIGXFSZ:
        return "file size limit exceeded";
    case SIGVTALRM:
        return "virtual timer expired";
    case SIGPROF:
        return "profiling timer expired";
    case SIGSYS:
        return "bad system call";
    default:
        return "signal " + std::to_string(sig);
    }
}

// exec_exit_status_error builds the *exec.ExitError payload and returns it as
// an error value. the tag and payload let errors.As recover the concrete type.
inline Error exec_exit_status_error(int status) {
    auto* ee = new ExecExitError();
    if (WIFSIGNALED(status)) {
        ee->code = -1;
        ee->text = "signal: " + exec_signal_text(WTERMSIG(status));
    } else {
        ee->code = WEXITSTATUS(status);
        ee->text = "exit status " + std::to_string(ee->code);
    }
    Error e;
    e.nil = false;
    e.msg = ee->text;
    e.ident = next_error_ident();
    e.tag = any_tag<ExecExitError*>();
    e.payload = std::shared_ptr<void>(new ExecExitError*(ee));
    return e;
}

inline void exec_attach_stderr(Error& err, const Slice<std::uint8_t>& data) {
    if (err.nil || err.tag != any_tag<ExecExitError*>() || !err.payload) {
        return;
    }
    ExecExitError* ee = *static_cast<ExecExitError**>(err.payload.get());
    if (ee != nullptr) {
        ee->stderr_bytes = data;
    }
}

// writes captured bytes into a concrete io.Writer carried in an Any.
inline void exec_stream_write(Any& w, const std::string& data) {
    if (w.data == nullptr) {
        return;
    }
    if (w.tag == any_tag<OsFile*>()) {
        OsFile* f = *static_cast<OsFile**>(w.data.get());
        if (f != nullptr && !data.empty()) {
            os_file_write_string(f, data);
        }
        return;
    }
    if (w.tag == any_tag<BufWriter*>()) {
        BufWriter* b = *static_cast<BufWriter**>(w.data.get());
        if (b != nullptr && !data.empty()) {
            bufio_writer_write_string(b, data);
        }
        return;
    }
    if (w.tag == any_tag<StrBuilder*>()) {
        StrBuilder* b = *static_cast<StrBuilder**>(w.data.get());
        if (b != nullptr) {
            strings_builder_write_string(b, data);
        }
        return;
    }
    if (w.tag == any_tag<ByteBuffer*>()) {
        ByteBuffer* b = *static_cast<ByteBuffer**>(w.data.get());
        if (b != nullptr) {
            bytes_buffer_write_string(b, data);
        }
        return;
    }
}

// a concrete fd for a stream that can be handed straight to the child.
inline bool exec_stream_fd(Any& s, int* fd) {
    if (s.data == nullptr || s.tag != any_tag<OsFile*>()) {
        return false;
    }
    OsFile* f = *static_cast<OsFile**>(s.data.get());
    if (f == nullptr || f->closed) {
        return false;
    }
    *fd = f->fd;
    return true;
}

// reads the remaining bytes from a concrete io.Reader carried in an Any.
inline std::string exec_stream_read_all(Any& r,
                                       std::size_t limit = 64 * 1024 * 1024) {
    if (r.data == nullptr) {
        return "";
    }
    std::string out;
    auto buf = std::make_shared<std::vector<std::uint8_t>>(4096);
    while (true) {
        Slice<std::uint8_t> p(buf, 0, 4096, 4096);
        std::int64_t n = 0;
        Error err;
        if (r.tag == any_tag<BufReader*>()) {
            BufReader* b = *static_cast<BufReader**>(r.data.get());
            if (b == nullptr) {
                break;
            }
            auto res = bufio_reader_read(b, p);
            n = std::get<0>(res);
            err = std::get<1>(res);
        } else if (r.tag == any_tag<StrReader*>()) {
            StrReader* b = *static_cast<StrReader**>(r.data.get());
            if (b == nullptr) {
                break;
            }
            auto res = strings_reader_read(b, p);
            n = std::get<0>(res);
            err = std::get<1>(res);
        } else if (r.tag == any_tag<ByteBuffer*>()) {
            ByteBuffer* b = *static_cast<ByteBuffer**>(r.data.get());
            if (b == nullptr) {
                break;
            }
            auto res = bytes_buffer_read(b, p);
            n = std::get<0>(res);
            err = std::get<1>(res);
        } else if (r.tag == any_tag<OsFile*>()) {
            OsFile* b = *static_cast<OsFile**>(r.data.get());
            if (b == nullptr) {
                break;
            }
            auto res = os_file_read_raw(b, p.buf->data(), p.len);
            n = std::get<0>(res);
            err = std::get<1>(res);
        } else {
            break;
        }
        if (n > 0) {
            const std::size_t got = static_cast<std::size_t>(n);
            if (out.size() > limit || got > limit - out.size()) {
                panic(std::string("exec: stream is larger than ")
                      + std::to_string(limit) + " bytes");
            }
            out.append(reinterpret_cast<const char*>(buf->data()), got);
        }
        if (!err.nil || n <= 0) {
            break;
        }
    }
    return out;
}

// searches PATH for a bare name. empty PATH components are ignored so the
// current directory is never trusted implicitly through PATH.
inline std::string exec_path_search(const std::string& file, bool* ok) {
    std::string path;
    {
        std::lock_guard<std::recursive_mutex> lock(os_env_mutex());
        const char* path_env = std::getenv("PATH");
        path = path_env != nullptr ? path_env : "";
    }
    std::size_t start = 0;
    while (true) {
        std::size_t end = path.find(':', start);
        std::string dir = end == std::string::npos
            ? path.substr(start)
            : path.substr(start, end - start);
        if (!dir.empty()) {
            std::string candidate = dir + "/" + file;
            struct stat st;
            if (::stat(candidate.c_str(), &st) == 0 && !S_ISDIR(st.st_mode)
                && ::access(candidate.c_str(), X_OK) == 0) {
                *ok = true;
                return candidate;
            }
        }
        if (end == std::string::npos) {
            break;
        }
        start = end + 1;
    }
    *ok = false;
    return "";
}

// LookPath returns the path of the executable and the same errors go reports.
inline std::tuple<std::string, Error> exec_look_path(const std::string& file) {
    if (file.find('/') != std::string::npos) {
        struct stat st;
        if (::stat(file.c_str(), &st) != 0) {
            Error cause = new_sys_error("stat " + file + ": "
                + os_reason(ENOENT), ENOENT);
            Error e = new_wrapped_error("exec: \"" + file + "\": stat "
                + file + ": " + os_reason(ENOENT), cause);
            return std::make_tuple(std::string(), e);
        }
        if (S_ISDIR(st.st_mode) || ::access(file.c_str(), X_OK) != 0) {
            Error cause = os_err_permission();
            Error e = new_wrapped_error("exec: \"" + file
                + "\": permission denied", cause);
            return std::make_tuple(std::string(), e);
        }
        return std::make_tuple(file, Error{});
    }
    bool ok = false;
    std::string found = exec_path_search(file, &ok);
    if (ok) {
        return std::make_tuple(found, Error{});
    }
    Error e = new_wrapped_error("exec: \"" + file
        + "\": executable file not found in $PATH", exec_err_not_found());
    return std::make_tuple(std::string(), e);
}

inline OsCmd* exec_command(const std::string& name,
                           const Slice<std::string>& rest) {
    OsCmd* c = new OsCmd();
    c->path = name;
    auto argv = std::make_shared<std::vector<std::string>>();
    argv->push_back(name);
    std::size_t i = 0;
    while (i < rest.len) {
        argv->push_back(rest[i]);
        i += 1;
    }
    c->args = Slice<std::string>(argv, 0, argv->size(), argv->size());
    if (name.find('/') == std::string::npos && !name.empty()) {
        bool ok = false;
        std::string found = exec_path_search(name, &ok);
        if (ok) {
            c->path = found;
        } else {
            c->err = new_wrapped_error("exec: \"" + name
                + "\": executable file not found in $PATH",
                exec_err_not_found());
        }
    }
    return c;
}

inline int exec_open_null(int flags) {
    return ::open("/dev/null", flags);
}

// start forks the child and leaves the parent-side pipe ends on the command.
inline Error exec_start(OsCmd* c) {
    if (c == nullptr) {
        panic("runtime error: invalid memory address or nil pointer dereference");
    }
    if (c->started) {
        return exec_already_started();
    }
    if (!c->err.nil) {
        return c->err;
    }
    if (c->path.empty()) {
        c->err = new_error("exec: no command");
        return c->err;
    }
    c->waited = false;
    // go ignores SIGPIPE for everything but the standard streams. the writer
    // thread below can hit a closed pipe when the child exits early, and the
    // default action would kill the whole program. keep the disposition once.
    static std::once_flag sigpipe_once;
    std::call_once(sigpipe_once, []() {
        struct sigaction sa;
        std::memset(&sa, 0, sizeof(sa));
        sa.sa_handler = SIG_IGN;
        sigemptyset(&sa.sa_mask);
        sa.sa_flags = 0;
        (void)::sigaction(SIGPIPE, &sa, nullptr);
    });
    // go's standard streams are unbuffered. flush the c++ streams before the
    // child inherits the descriptor, so its output lands after ours.
    std::cout.flush();
    std::cerr.flush();

    int in_pipe[2] = {-1, -1};
    int out_pipe[2] = {-1, -1};
    int err_pipe[2] = {-1, -1};
    int child_in = -1;
    int child_out = -1;
    int child_err = -1;
    bool own_in = false;
    bool own_out = false;
    bool own_err = false;

    // stdin: a concrete file hands its fd to the child, anything else is read
    // into memory and written through a pipe.
    if (!exec_stream_fd(c->stdin_any, &child_in)) {
        if (::pipe(in_pipe) != 0) {
            return new_sys_error("exec: pipe: " + os_reason(errno),
                errno);
        }
        child_in = in_pipe[0];
        c->in_fd = in_pipe[1];
        own_in = true;
    }
    // stdout and stderr: capture into a pipe when the destination is an
    // in-memory writer or when the caller asked for Output/CombinedOutput.
    bool out_pipe_needed = c->capture_out || c->combine
        || !exec_stream_fd(c->stdout_any, &child_out);
    if (out_pipe_needed) {
        if (::pipe(out_pipe) != 0) {
            if (own_in) {
                ::close(in_pipe[0]);
                ::close(in_pipe[1]);
            }
            return new_sys_error("exec: pipe: " + os_reason(errno),
                errno);
        }
        child_out = out_pipe[1];
        c->out_fd = out_pipe[0];
        own_out = true;
    }
    bool err_pipe_needed = c->capture_err || c->combine
        || !exec_stream_fd(c->stderr_any, &child_err);
    if (err_pipe_needed) {
        if (::pipe(err_pipe) != 0) {
            if (own_in) {
                ::close(in_pipe[0]);
                ::close(in_pipe[1]);
            }
            if (own_out) {
                ::close(out_pipe[0]);
                ::close(out_pipe[1]);
            }
            return new_sys_error("exec: pipe: " + os_reason(errno),
                errno);
        }
        child_err = err_pipe[1];
        c->err_fd = err_pipe[0];
        own_err = true;
    }

    int exec_err_pipe[2] = {-1, -1};
    if (::pipe(exec_err_pipe) != 0) {
        if (own_in) {
            ::close(in_pipe[0]);
            ::close(in_pipe[1]);
        }
        if (own_out) {
            ::close(out_pipe[0]);
            ::close(out_pipe[1]);
        }
        if (own_err) {
            ::close(err_pipe[0]);
            ::close(err_pipe[1]);
        }
        return new_sys_error("exec: pipe: " + os_reason(errno),
            errno);
    }
    ::fcntl(exec_err_pipe[1], F_SETFD, FD_CLOEXEC);

    // build argv and envp before fork, so the child only makes async signal
    // safe calls.
    auto argv_store = std::make_shared<std::vector<std::string>>();
    if (c->args.buf == nullptr) {
        argv_store->push_back(c->path);
    } else {
        std::size_t ai = 0;
        while (ai < c->args.len) {
            argv_store->push_back(c->args[ai]);
            ai += 1;
        }
    }
    std::vector<char*> argv;
    for (std::string& s : *argv_store) {
        argv.push_back(const_cast<char*>(s.c_str()));
    }
    argv.push_back(nullptr);

    std::vector<std::string> env_store;
    std::vector<char*> envp;
    if (c->env.buf != nullptr) {
        std::size_t ei = 0;
        while (ei < c->env.len) {
            env_store.push_back(c->env[ei]);
            ei += 1;
        }
    } else {
        // capture the inherited environment before fork under the env lock;
        // the child must not walk environ after fork in a threaded process.
        std::lock_guard<std::recursive_mutex> lock(os_env_mutex());
        char** p = ::environ;
        while (p != nullptr && *p != nullptr) {
            env_store.push_back(*p);
            p += 1;
        }
    }
    for (std::string& s : env_store) {
        envp.push_back(const_cast<char*>(s.c_str()));
    }
    envp.push_back(nullptr);

    // execve does not search PATH. Go's Start passes the stored path straight
    // to the kernel too, so a manually set bare name fails exactly as it does
    // there; exec.Command has already resolved the name through LookPath.

    // revalidate the executable just before fork to narrow TOCTOU races.
    {
        struct stat st;
        if (::stat(c->path.c_str(), &st) != 0 || S_ISDIR(st.st_mode)
            || ::access(c->path.c_str(), X_OK) != 0) {
            Error e = new_sys_error("fork/exec " + c->path + ": "
                + os_reason(errno == 0 ? EACCES : errno),
                errno == 0 ? EACCES : errno);
            ::close(exec_err_pipe[0]);
            ::close(exec_err_pipe[1]);
            if (own_in) {
                ::close(in_pipe[0]);
                ::close(in_pipe[1]);
            }
            if (own_out) {
                ::close(out_pipe[0]);
                ::close(out_pipe[1]);
            }
            if (own_err) {
                ::close(err_pipe[0]);
                ::close(err_pipe[1]);
            }
            return e;
        }
    }

    std::string stdin_data;
    if (own_in && c->stdin_any.data != nullptr) {
        stdin_data = exec_stream_read_all(c->stdin_any);
    }

    pid_t pid = ::fork();
    if (pid < 0) {
        Error e = new_sys_error("exec: fork: " + os_reason(errno),
            errno);
        ::close(exec_err_pipe[0]);
        ::close(exec_err_pipe[1]);
        if (own_in) {
            ::close(in_pipe[0]);
            ::close(in_pipe[1]);
        }
        if (own_out) {
            ::close(out_pipe[0]);
            ::close(out_pipe[1]);
        }
        if (own_err) {
            ::close(err_pipe[0]);
            ::close(err_pipe[1]);
        }
        return e;
    }
    if (pid == 0) {
        const int keep_fd = exec_err_pipe[1];
        ::close(exec_err_pipe[0]);
        ::dup2(child_in >= 0 ? child_in : exec_open_null(O_RDONLY | O_CLOEXEC), 0);
        ::dup2(child_out >= 0 ? child_out : exec_open_null(O_WRONLY | O_CLOEXEC), 1);
        ::dup2(child_err >= 0 ? child_err : exec_open_null(O_WRONLY | O_CLOEXEC), 2);
        // close inherited descriptors except stdio and the exec-error pipe.
        os_closefrom_except(3, keep_fd);
        if (!c->dir.empty()) {
            if (::chdir(c->dir.c_str()) != 0) {
                int code = -errno;
                ssize_t ignored = ::write(keep_fd, &code, sizeof code);
                (void)ignored;
                ::_exit(127);
            }
        }
        ::execve(c->path.c_str(), argv.data(), envp.data());
        int code = errno;
        ssize_t ignored = ::write(keep_fd, &code, sizeof code);
        (void)ignored;
        ::_exit(127);
    }

    // parent
    ::close(exec_err_pipe[1]);
    if (own_in) {
        ::close(in_pipe[0]);
    }
    if (own_out) {
        ::close(out_pipe[1]);
    }
    if (own_err) {
        ::close(err_pipe[1]);
    }
    int child_errno = 0;
    ssize_t got = 0;
    do {
        got = ::read(exec_err_pipe[0], &child_errno, sizeof child_errno);
    } while (got < 0 && errno == EINTR);
    ::close(exec_err_pipe[0]);
    if (got == static_cast<ssize_t>(sizeof(int))) {
        int st = 0;
        ::waitpid(pid, &st, 0);
        if (own_in) {
            ::close(c->in_fd);
            c->in_fd = -1;
        }
        if (own_out) {
            ::close(c->out_fd);
            c->out_fd = -1;
        }
        if (own_err) {
            ::close(c->err_fd);
            c->err_fd = -1;
        }
        std::string reason = os_reason(child_errno < 0 ? -child_errno
                                                       : child_errno);
        if (child_errno < 0) {
            int code = -child_errno;
            return new_sys_error("chdir " + c->dir + ": " + reason, code);
        }
        return new_sys_error("fork/exec " + c->path + ": " + reason,
            child_errno);
    }

    c->started = true;
    c->pid = static_cast<int>(pid);
    c->stdin_data = stdin_data;
    c->have_stdin_data = true;
    return Error{};
}

// drains both capture pipes in arrival order, so CombinedOutput keeps the
// interleaving of stdout and stderr. output is capped to avoid unbounded
// growth; on overflow the child is killed and a descriptive error is returned.
inline Error exec_drain(pid_t pid, int* out_fd, int* err_fd, std::string* out,
                        std::string* err) {
    constexpr std::size_t limit = 64u * 1024u * 1024u;
    char buf[8192];
    bool overflow = false;
    while (*out_fd >= 0 || *err_fd >= 0) {
        struct pollfd fds[2];
        int n = 0;
        int oi = -1;
        int ei = -1;
        if (*out_fd >= 0) {
            oi = n;
            fds[n].fd = *out_fd;
            fds[n].events = POLLIN;
            fds[n].revents = 0;
            n += 1;
        }
        if (*err_fd >= 0) {
            ei = n;
            fds[n].fd = *err_fd;
            fds[n].events = POLLIN;
            fds[n].revents = 0;
            n += 1;
        }
        if (n == 0) {
            break;
        }
        int rc = ::poll(fds, static_cast<nfds_t>(n), -1);
        if (rc < 0) {
            if (errno == EINTR) {
                continue;
            }
            break;
        }
        if (oi >= 0 && (fds[oi].revents & (POLLIN | POLLHUP | POLLERR))) {
            ssize_t got = ::read(*out_fd, buf, sizeof buf);
            if (got > 0) {
                if (!overflow) {
                    const std::size_t total = out->size() + err->size()
                        + static_cast<std::size_t>(got);
                    if (out == err) {
                        if (out->size() + static_cast<std::size_t>(got) > limit) {
                            overflow = true;
                            (void)::kill(pid, SIGKILL);
                        } else {
                            out->append(buf, static_cast<std::size_t>(got));
                        }
                    } else {
                        if (total > limit) {
                            overflow = true;
                            (void)::kill(pid, SIGKILL);
                        } else {
                            out->append(buf, static_cast<std::size_t>(got));
                        }
                    }
                }
            } else if (got == 0 || (got < 0 && errno != EINTR)) {
                ::close(*out_fd);
                *out_fd = -1;
            }
        }
        if (ei >= 0 && (fds[ei].revents & (POLLIN | POLLHUP | POLLERR))) {
            ssize_t got = ::read(*err_fd, buf, sizeof buf);
            if (got > 0) {
                if (!overflow) {
                    const std::size_t total = out->size() + err->size()
                        + static_cast<std::size_t>(got);
                    if (out == err) {
                        if (err->size() + static_cast<std::size_t>(got) > limit) {
                            overflow = true;
                            (void)::kill(pid, SIGKILL);
                        } else {
                            err->append(buf, static_cast<std::size_t>(got));
                        }
                    } else {
                        if (total > limit) {
                            overflow = true;
                            (void)::kill(pid, SIGKILL);
                        } else {
                            err->append(buf, static_cast<std::size_t>(got));
                        }
                    }
                }
            } else if (got == 0 || (got < 0 && errno != EINTR)) {
                ::close(*err_fd);
                *err_fd = -1;
            }
        }
    }
    if (overflow) {
        return new_error("exec: output is larger than 67108864 bytes");
    }
    return Error{};
}

inline Error exec_wait(OsCmd* c) {
    if (c == nullptr) {
        panic("runtime error: invalid memory address or nil pointer dereference");
    }
    if (!c->started) {
        return exec_not_started();
    }
    if (c->waited) {
        return exec_already_waited();
    }
    c->waited = true;

    std::string stdin_data;
    stdin_data.swap(c->stdin_data);
    c->have_stdin_data = false;
    int in_fd = c->in_fd;
    c->in_fd = -1;
    std::thread writer;
    if (in_fd >= 0) {
        writer = std::thread([in_fd, stdin_data]() {
            std::size_t off = 0;
            while (off < stdin_data.size()) {
                ssize_t n = ::write(in_fd, stdin_data.data() + off,
                                    stdin_data.size() - off);
                if (n > 0) {
                    off += static_cast<std::size_t>(n);
                } else if (n < 0 && errno == EINTR) {
                    continue;
                } else {
                    break;
                }
            }
            ::close(in_fd);
        });
    }

    std::string out;
    std::string err;
    int out_fd = c->out_fd;
    int err_fd = c->err_fd;
    c->out_fd = -1;
    c->err_fd = -1;
    Error drain_err;
    if (c->combine) {
        drain_err = exec_drain(static_cast<pid_t>(c->pid), &out_fd, &err_fd,
                               &out, &out);
    } else {
        drain_err = exec_drain(static_cast<pid_t>(c->pid), &out_fd, &err_fd,
                               &out, &err);
    }
    if (writer.joinable()) {
        writer.join();
    }

    int status = 0;
    pid_t got = 0;
    do {
        got = ::waitpid(static_cast<pid_t>(c->pid), &status, 0);
    } while (got < 0 && errno == EINTR);
    if (got < 0) {
        return new_sys_error("exec: wait: " + os_reason(errno),
            errno);
    }
    c->status = status;

    // deliver captured output to the concrete destinations.
    std::cout.flush();
    std::cerr.flush();
    if (c->combine) {
        if (c->capture_out) {
            c->captured_out = bytes_from_string(out);
        }
        exec_stream_write(c->stdout_any, out);
    } else {
        if (c->capture_out) {
            c->captured_out = bytes_from_string(out);
        } else {
            exec_stream_write(c->stdout_any, out);
        }
        if (c->capture_err) {
            c->captured_err = bytes_from_string(err);
        } else {
            exec_stream_write(c->stderr_any, err);
        }
    }

    if (!drain_err.nil) {
        return drain_err;
    }
    if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
        return Error{};
    }
    if (WIFSIGNALED(status) || WIFEXITED(status)) {
        return exec_exit_status_error(status);
    }
    return Error{};
}

inline Error exec_run(OsCmd* c) {
    Error err = exec_start(c);
    if (!err.nil) {
        return err;
    }
    return exec_wait(c);
}

inline std::tuple<Slice<std::uint8_t>, Error> exec_output(OsCmd* c) {
    if (c == nullptr) {
        panic("runtime error: invalid memory address or nil pointer dereference");
    }
    if (!c->stdout_any.is_nil()) {
        return std::make_tuple(Slice<std::uint8_t>(),
            new_error("exec: Stdout already set"));
    }
    c->capture_out = true;
    bool capture_err = c->stderr_any.is_nil();
    if (capture_err) {
        c->capture_err = true;
    }
    Error err = exec_run(c);
    if (!err.nil && capture_err) {
        exec_attach_stderr(err, c->captured_err);
    }
    return std::make_tuple(c->captured_out, err);
}

inline std::tuple<Slice<std::uint8_t>, Error> exec_combined_output(OsCmd* c) {
    if (c == nullptr) {
        panic("runtime error: invalid memory address or nil pointer dereference");
    }
    if (!c->stdout_any.is_nil()) {
        return std::make_tuple(Slice<std::uint8_t>(),
            new_error("exec: Stdout already set"));
    }
    if (!c->stderr_any.is_nil()) {
        return std::make_tuple(Slice<std::uint8_t>(),
            new_error("exec: Stderr already set"));
    }
    c->combine = true;
    c->capture_out = true;
    Error err = exec_run(c);
    return std::make_tuple(c->captured_out, err);
}

inline std::string exec_string(OsCmd* c) {
    if (c == nullptr) {
        panic("runtime error: invalid memory address or nil pointer dereference");
    }
    if (!c->err.nil) {
        // a command that failed to resolve reports the original arguments.
        std::string joined;
        std::size_t i = 0;
        while (i < c->args.len) {
            if (i > 0) {
                joined += " ";
            }
            joined += c->args[i];
            i += 1;
        }
        return joined;
    }
    if (c->path.empty()) {
        return "";
    }
    // report the resolved executable path plus the remaining arguments.
    std::string out = c->path;
    std::size_t i = 1;
    while (i < c->args.len) {
        out += " ";
        out += c->args[i];
        i += 1;
    }
    return out;
}

inline Slice<std::string> exec_environ(OsCmd* c) {
    if (c == nullptr) {
        panic("runtime error: invalid memory address or nil pointer dereference");
    }
    if (c->env.buf != nullptr) {
        return c->env;
    }
    auto out = std::make_shared<std::vector<std::string>>();
    std::lock_guard<std::recursive_mutex> lock(os_env_mutex());
    char** p = ::environ;
    while (p != nullptr && *p != nullptr) {
        out->push_back(*p);
        p += 1;
    }
    return Slice<std::string>(out, 0, out->size(), out->size());
}

// the *exec.ExitError methods.
inline std::string exec_exit_error(ExecExitError* e) {
    if (e == nullptr) {
        panic("runtime error: invalid memory address or nil pointer dereference");
    }
    return e->text;
}

inline int exec_exit_exit_code(ExecExitError* e) {
    if (e == nullptr) {
        panic("runtime error: invalid memory address or nil pointer dereference");
    }
    return e->code;
}

inline std::string exec_exit_string(ExecExitError* e) {
    return exec_exit_error(e);
}

} // namespace gocpp

#endif // GOCPP_STD_OS_EXEC_EXEC_HPP
