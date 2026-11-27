#include "stdlib/native/sys/sys_native.h"

#include "stdlib/native/native_util.h"
#include "stdlib/native/sys/sys_info.h"

#include <pwd.h>
#include <unistd.h>

#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

extern char** environ;

namespace virex {

namespace {

using native::real;
using native::text;
using native::want_text;

[[noreturn]] void fail(native_context& ctx, const char* what) {
    throw vm_error(std::string(what) + ": " + std::strerror(errno), ctx.pc);
}

value n_hostname(native_context& ctx, const value*, std::size_t) {
    if (!ctx.allow_env) {
        throw vm_error("sys_hostname is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    std::string name;
    if (!sysx::hostname(name)) {
        fail(ctx, "sys_hostname");
    }
    return text(ctx, name);
}

value n_uname(native_context& ctx, const value*, std::size_t) {
    if (!ctx.allow_env) {
        throw vm_error("sys_uname is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    sysx::system_info info;
    if (!sysx::uname(info)) {
        fail(ctx, "sys_uname");
    }
    object_header* out = ctx.h.alloc_map();
    native::set_text(ctx, out, "sysname", text(ctx, info.sysname));
    native::set_text(ctx, out, "nodename", text(ctx, info.nodename));
    native::set_text(ctx, out, "release", text(ctx, info.release));
    native::set_text(ctx, out, "version", text(ctx, info.version));
    native::set_text(ctx, out, "machine", text(ctx, info.machine));
    return make_obj(out);
}

value n_cwd(native_context& ctx, const value*, std::size_t) {
    if (!ctx.allow_fs_read) {
        throw vm_error("sys_cwd is disabled by sandbox policy", ctx.pc, "security");
    }
    std::string path;
    if (!sysx::cwd(path)) {
        fail(ctx, "sys_cwd");
    }
    return text(ctx, path);
}

value n_chdir(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_fs_write) {
        throw vm_error("sys_chdir is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    const std::string path = want_text(ctx, args[0], "sys_chdir");
    if (::chdir(path.c_str()) != 0) {
        fail(ctx, "sys_chdir");
    }
    return null_value;
}

value n_pid(native_context& ctx, const value*, std::size_t) {
    if (!ctx.allow_env) {
        throw vm_error("sys_pid is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    return make_int(static_cast<std::int64_t>(::getpid()));
}

value n_ppid(native_context& ctx, const value*, std::size_t) {
    if (!ctx.allow_env) {
        throw vm_error("sys_ppid is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    return make_int(static_cast<std::int64_t>(::getppid()));
}

value n_environ(native_context& ctx, const value*, std::size_t) {
    if (!ctx.allow_env) {
        throw vm_error("sys_environ is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    object_header* out = ctx.h.alloc_map();
    for (char** it = environ; it != nullptr && *it != nullptr; ++it) {
        const char* entry = *it;
        const char* eq = std::strchr(entry, '=');
        if (eq == nullptr) {
            continue;
        }
        const std::string name(entry, static_cast<std::size_t>(eq - entry));
        const std::string value_text(eq + 1);
        ctx.h.map_set(out, text(ctx, name), text(ctx, value_text));
    }
    return make_obj(out);
}

value n_setenv(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_env) {
        throw vm_error("sys_setenv is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    const std::string name = want_text(ctx, args[0], "sys_setenv");
    const std::string value_text = want_text(ctx, args[1], "sys_setenv");
    if (name.empty() || name.find('=') != std::string::npos) {
        throw vm_error("sys_setenv expects a name without '='", ctx.pc);
    }
    if (::setenv(name.c_str(), value_text.c_str(), 1) != 0) {
        fail(ctx, "sys_setenv");
    }
    return null_value;
}

value n_unsetenv(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_env) {
        throw vm_error("sys_unsetenv is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    const std::string name = want_text(ctx, args[0], "sys_unsetenv");
    if (name.empty() || name.find('=') != std::string::npos) {
        throw vm_error("sys_unsetenv expects a name without '='", ctx.pc);
    }
    if (::unsetenv(name.c_str()) != 0) {
        fail(ctx, "sys_unsetenv");
    }
    return null_value;
}

value n_platform(native_context& ctx, const value*, std::size_t) {
    if (!ctx.allow_env) {
        throw vm_error("sys_platform is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    sysx::system_info info;
    if (!sysx::uname(info)) {
        fail(ctx, "sys_platform");
    }
    std::string name = info.sysname;
    for (char& c : name) {
        if (c >= 'A' && c <= 'Z') {
            c = static_cast<char>(c - 'A' + 'a');
        }
    }
    return text(ctx, name);
}

value n_arch(native_context& ctx, const value*, std::size_t) {
    if (!ctx.allow_env) {
        throw vm_error("sys_arch is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    sysx::system_info info;
    if (!sysx::uname(info)) {
        fail(ctx, "sys_arch");
    }
    return text(ctx, info.machine);
}

value n_which(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_fs_read) {
        throw vm_error("sys_which is disabled by sandbox policy", ctx.pc, "security");
    }
    const std::string program = want_text(ctx, args[0], "sys_which");
    std::string path;
    if (!sysx::which(program, path, ctx.allow_env)) {
        return null_value;
    }
    return text(ctx, path);
}

value n_uptime(native_context& ctx, const value*, std::size_t) {
    if (!ctx.allow_env) {
        throw vm_error("sys_uptime is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    const std::int64_t seconds = sysx::uptime_seconds();
    if (seconds < 0) {
        throw vm_error("sys_uptime is not available on this platform", ctx.pc);
    }
    return make_int(seconds);
}

value n_loadavg(native_context& ctx, const value*, std::size_t) {
    if (!ctx.allow_env) {
        throw vm_error("sys_loadavg is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    double one = 0.0;
    double five = 0.0;
    double fifteen = 0.0;
    if (!sysx::loadavg(one, five, fifteen)) {
        fail(ctx, "sys_loadavg");
    }
    std::vector<value> out{real(ctx, one), real(ctx, five), real(ctx, fifteen)};
    return native::list(ctx, out);
}

value n_nproc(native_context& ctx, const value*, std::size_t) {
    if (!ctx.allow_env) {
        throw vm_error("sys_nproc is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    return make_int(sysx::processor_count());
}

value n_memory(native_context& ctx, const value*, std::size_t) {
    if (!ctx.allow_env) {
        throw vm_error("sys_memory is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    std::int64_t total = 0;
    std::int64_t free_bytes = 0;
    std::int64_t available = 0;
    if (!sysx::memory(total, free_bytes, available)) {
        throw vm_error("sys_memory is not available on this platform", ctx.pc);
    }
    object_header* out = ctx.h.alloc_map();
    native::set_text(ctx, out, "total", make_int(total));
    native::set_text(ctx, out, "free", make_int(free_bytes));
    native::set_text(ctx, out, "available", make_int(available));
    return make_obj(out);
}

value n_user(native_context& ctx, const value*, std::size_t) {
    if (!ctx.allow_env) {
        throw vm_error("sys_user is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    const struct passwd* pw = ::getpwuid(::getuid());
    if (pw == nullptr) {
        fail(ctx, "sys_user");
    }
    return text(ctx, pw->pw_name);
}

value n_home(native_context& ctx, const value*, std::size_t) {
    if (!ctx.allow_env) {
        throw vm_error("sys_home is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    const char* home = std::getenv("HOME");
    if (home == nullptr) {
        return null_value;
    }
    return text(ctx, home);
}

value n_shell(native_context& ctx, const value*, std::size_t) {
    if (!ctx.allow_env) {
        throw vm_error("sys_shell is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    const char* shell = std::getenv("SHELL");
    if (shell == nullptr || shell[0] == '\0') {
        return text(ctx, "/bin/sh");
    }
    return text(ctx, shell);
}

} // namespace

const native_entry sys_native_table[] = {
    {"sys_hostname", 0, n_hostname},
    {"sys_uname", 0, n_uname},
    {"sys_cwd", 0, n_cwd},
    {"sys_chdir", 1, n_chdir},
    {"sys_pid", 0, n_pid},
    {"sys_ppid", 0, n_ppid},
    {"sys_environ", 0, n_environ},
    {"sys_setenv", 2, n_setenv},
    {"sys_unsetenv", 1, n_unsetenv},
    {"sys_platform", 0, n_platform},
    {"sys_arch", 0, n_arch},
    {"sys_which", 1, n_which},
    {"sys_uptime", 0, n_uptime},
    {"sys_loadavg", 0, n_loadavg},
    {"sys_nproc", 0, n_nproc},
    {"sys_memory", 0, n_memory},
    {"sys_user", 0, n_user},
    {"sys_home", 0, n_home},
    {"sys_shell", 0, n_shell},
};

const std::size_t sys_native_count =
    sizeof(sys_native_table) / sizeof(sys_native_table[0]);

} // namespace virex
