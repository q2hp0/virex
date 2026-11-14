#include "stdlib/native/process/process_native.h"

#include "common/error.h"
#include "gc/heap/heap.h"

#include <fcntl.h>
#include <poll.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cerrno>
#include <csignal>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace virex {

namespace {

constexpr std::size_t output_limit = 64 * 1024 * 1024;

std::string want_text(native_context& ctx, value v, const char* what) {
    object_header* o = ctx.h.object_of(v);
    if (o == nullptr || o->kind != obj_kind::string) {
        throw vm_error(std::string(what) + " expects a string", ctx.pc);
    }
    return std::string(string_data(o), o->length);
}

object_header* want_list(native_context& ctx, value v, const char* what) {
    object_header* o = ctx.h.object_of(v);
    if (o == nullptr || o->kind != obj_kind::list) {
        throw vm_error(std::string(what) + " expects a list", ctx.pc);
    }
    return o;
}

value make_text(native_context& ctx, const std::string& text) {
    return make_obj(ctx.h.alloc_string(text.data(), text.size()));
}

bool is_null(value v) {
    return v == null_value;
}

std::vector<std::string> want_argv(native_context& ctx, value v,
                                   const char* what) {
    object_header* list = want_list(ctx, v, what);
    std::vector<std::string> argv;
    argv.reserve(list->length);
    for (std::uint32_t i = 0; i < list->length; ++i) {
        argv.push_back(want_text(ctx, list_data(list)[i], what));
    }
    if (argv.empty() || argv[0].empty()) {
        throw vm_error(std::string(what) + " expects a program name", ctx.pc);
    }
    return argv;
}

// one event loop covers stdin, stdout, and stderr. writing the whole input
// first would deadlock as soon as the child fills an output pipe while we are
// still blocked on its input.
value run_child(native_context& ctx, std::vector<std::string> argv,
                const std::string* input, const char* what) {
    int in_pipe[2] = {-1, -1};
    int out_pipe[2] = {-1, -1};
    int err_pipe[2] = {-1, -1};

    auto cleanup = [&] {
        for (int* fd : {&in_pipe[0], &in_pipe[1], &out_pipe[0], &out_pipe[1],
                        &err_pipe[0], &err_pipe[1]}) {
            if (*fd >= 0) {
                ::close(*fd);
                *fd = -1;
            }
        }
    };

    if (input != nullptr && ::pipe(in_pipe) != 0) {
        cleanup();
        throw vm_error(std::string(what) + ": " + std::strerror(errno),
                       ctx.pc);
    }
    if (::pipe(out_pipe) != 0 || ::pipe(err_pipe) != 0) {
        cleanup();
        throw vm_error(std::string(what) + ": " + std::strerror(errno),
                       ctx.pc);
    }

    // writing to a pipe whose reader exited must not kill the vm.
    std::signal(SIGPIPE, SIG_IGN);

    std::vector<char*> raw;
    raw.reserve(argv.size() + 1);
    for (auto& part : argv) {
        raw.push_back(part.data());
    }
    raw.push_back(nullptr);

    pid_t pid = ::fork();
    if (pid < 0) {
        cleanup();
        throw vm_error(std::string(what) + ": " + std::strerror(errno),
                       ctx.pc);
    }
    if (pid == 0) {
        if (input != nullptr) {
            ::dup2(in_pipe[0], STDIN_FILENO);
        } else {
            const int null = ::open("/dev/null", O_RDONLY);
            if (null >= 0) {
                ::dup2(null, STDIN_FILENO);
                ::close(null);
            }
        }
        ::dup2(out_pipe[1], STDOUT_FILENO);
        ::dup2(err_pipe[1], STDERR_FILENO);
        for (int fd : {in_pipe[0], in_pipe[1], out_pipe[0], out_pipe[1],
                       err_pipe[0], err_pipe[1]}) {
            if (fd >= 0) {
                ::close(fd);
            }
        }
        ::execvp(raw[0], raw.data());
        // the usual shell convention for a program that could not start
        ::_exit(127);
    }

    if (input != nullptr) {
        ::close(in_pipe[0]);
        in_pipe[0] = -1;
    }
    ::close(out_pipe[1]);
    out_pipe[1] = -1;
    ::close(err_pipe[1]);
    err_pipe[1] = -1;

    if (in_pipe[1] >= 0) {
        fcntl(in_pipe[1], F_SETFL, fcntl(in_pipe[1], F_GETFL, 0) | O_NONBLOCK);
    }
    fcntl(out_pipe[0], F_SETFL, fcntl(out_pipe[0], F_GETFL, 0) | O_NONBLOCK);
    fcntl(err_pipe[0], F_SETFL, fcntl(err_pipe[0], F_GETFL, 0) | O_NONBLOCK);

    std::string out;
    std::string err;
    std::size_t written = 0;
    // the locals own these now; leaving copies in the arrays would close them
    // twice on the way out
    int stdin_fd = in_pipe[1];
    in_pipe[1] = -1;
    int stdout_fd = out_pipe[0];
    out_pipe[0] = -1;
    int stderr_fd = err_pipe[0];
    err_pipe[0] = -1;

    auto close_streams = [&] {
        for (int* fd : {&stdin_fd, &stdout_fd, &stderr_fd}) {
            if (*fd >= 0) {
                ::close(*fd);
                *fd = -1;
            }
        }
        cleanup();
    };

    auto close_stdin = [&] {
        if (stdin_fd >= 0) {
            ::close(stdin_fd);
            stdin_fd = -1;
        }
    };
    if (stdin_fd >= 0 && (input == nullptr || input->empty())) {
        close_stdin();
    }

    while (stdout_fd >= 0 || stderr_fd >= 0 || stdin_fd >= 0) {
        pollfd fds[3];
        int count = 0;
        int stdin_slot = -1;
        int stdout_slot = -1;
        int stderr_slot = -1;
        if (stdin_fd >= 0) {
            stdin_slot = count;
            fds[count++] = pollfd{stdin_fd, POLLOUT, 0};
        }
        if (stdout_fd >= 0) {
            stdout_slot = count;
            fds[count++] = pollfd{stdout_fd, POLLIN, 0};
        }
        if (stderr_fd >= 0) {
            stderr_slot = count;
            fds[count++] = pollfd{stderr_fd, POLLIN, 0};
        }

        int ready = 0;
        do {
            ready = ::poll(fds, static_cast<nfds_t>(count), -1);
        } while (ready < 0 && errno == EINTR);
        if (ready < 0) {
            ::kill(pid, SIGKILL);
            (void)::waitpid(pid, nullptr, 0);
            close_streams();
            throw vm_error(std::string(what) + ": " + std::strerror(errno),
                           ctx.pc);
        }

        if (stdin_slot >= 0 && fds[stdin_slot].revents != 0) {
            const std::size_t left = input->size() - written;
            const std::size_t chunk = left < 4096 ? left : 4096;
            ssize_t n = ::write(stdin_fd, input->data() + written, chunk);
            if (n > 0) {
                written += static_cast<std::size_t>(n);
                if (written == input->size()) {
                    close_stdin();
                }
            } else if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK &&
                       errno != EINTR) {
                // the child stopped reading; the rest is its loss
                close_stdin();
            }
        }

        auto drain = [&](int slot, int& fd, std::string& sink) {
            if (slot < 0 || fds[slot].revents == 0) {
                return;
            }
            char buffer[8192];
            ssize_t n = ::read(fd, buffer, sizeof(buffer));
            if (n > 0) {
                if (sink.size() + static_cast<std::size_t>(n) >
                    output_limit) {
                    ::kill(pid, SIGKILL);
                    (void)::waitpid(pid, nullptr, 0);
                    close_streams();
                    throw vm_error(std::string(what) +
                                       ": output is larger than " +
                                       std::to_string(output_limit) + " bytes",
                                   ctx.pc);
                }
                sink.append(buffer, static_cast<std::size_t>(n));
            } else if (n == 0 || (errno != EAGAIN && errno != EWOULDBLOCK &&
                                  errno != EINTR)) {
                ::close(fd);
                fd = -1;
            }
        };
        drain(stdout_slot, stdout_fd, out);
        drain(stderr_slot, stderr_fd, err);
    }

    close_streams();

    int status = 0;
    while (::waitpid(pid, &status, 0) < 0) {
        if (errno != EINTR) {
            throw vm_error(std::string(what) + ": " + std::strerror(errno),
                           ctx.pc);
        }
    }
    int code = 0;
    if (WIFEXITED(status)) {
        code = WEXITSTATUS(status);
    } else if (WIFSIGNALED(status)) {
        code = 128 + WTERMSIG(status);
    } else {
        code = 1;
    }

    object_header* result = ctx.h.alloc_list(3);
    value* items = list_data(result);
    items[0] = make_int(code);
    items[1] = make_text(ctx, out);
    items[2] = make_text(ctx, err);
    return make_obj(result);
}

value n_process_run(native_context& ctx, const value* args, std::size_t) {
    std::vector<std::string> argv = want_argv(ctx, args[0], "process_run");
    std::string input;
    bool has_input = !is_null(args[1]);
    if (has_input) {
        input = want_text(ctx, args[1], "process_run");
    }
    return run_child(ctx, std::move(argv), has_input ? &input : nullptr,
                     "process_run");
}

value n_process_shell(native_context& ctx, const value* args, std::size_t) {
    std::string command = want_text(ctx, args[0], "process_shell");
    if (command.empty()) {
        throw vm_error("process_shell expects a command", ctx.pc);
    }
    std::string input;
    bool has_input = !is_null(args[1]);
    if (has_input) {
        input = want_text(ctx, args[1], "process_shell");
    }
    std::vector<std::string> argv{"/bin/sh", "-c", command};
    return run_child(ctx, std::move(argv), has_input ? &input : nullptr,
                     "process_shell");
}

} // namespace

const native_entry process_native_table[] = {
    {"process_run", 2, n_process_run},
    {"process_shell", 2, n_process_shell},
};

const std::size_t process_native_count =
    sizeof(process_native_table) / sizeof(process_native_table[0]);

} // namespace virex
