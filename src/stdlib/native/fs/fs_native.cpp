#include "stdlib/native/fs/fs_native.h"

#include "stdlib/native/fs/fs_io.h"
#include "stdlib/native/fs/fs_ops.h"
#include "stdlib/native/native_util.h"

#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <system_error>
#include <vector>

namespace virex {

namespace {

using native::text;
using native::want_int;
using native::want_text;

constexpr std::size_t read_limit = 256 * 1024 * 1024;

[[noreturn]] void fail(native_context& ctx, const char* what,
                       const std::error_code& ec) {
    throw vm_error(std::string(what) + ": " + ec.message(), ctx.pc, "os",
                   "runtime", ec ? ec.value() : 0);
}

void require_fs_read(native_context& ctx, const char* what) {
    if (!ctx.allow_fs_read) {
        throw vm_error(std::string(what) + " is disabled by sandbox policy",
                       ctx.pc, "security");
    }
}

void require_fs_write(native_context& ctx, const char* what) {
    if (!ctx.allow_fs_write) {
        throw vm_error(std::string(what) + " is disabled by sandbox policy",
                       ctx.pc, "security");
    }
}

value info_map(native_context& ctx, const fsx::file_info& info) {
    object_header* out = ctx.h.alloc_map();
    native::set_text(ctx, out, "size", make_int(static_cast<std::int64_t>(info.size)));
    native::set_text(ctx, out, "mode", make_int(info.mode));
    native::set_text(ctx, out, "inode", make_int(static_cast<std::int64_t>(info.inode)));
    native::set_text(ctx, out, "mtime", make_int(info.mtime));
    native::set_text(ctx, out, "atime", make_int(info.atime));
    native::set_text(ctx, out, "ctime", make_int(info.ctime));
    native::set_text(ctx, out, "uid", make_int(info.uid));
    native::set_text(ctx, out, "gid", make_int(info.gid));
    native::set_text(ctx, out, "is_file", make_int(info.is_file ? 1 : 0));
    native::set_text(ctx, out, "is_dir", make_int(info.is_dir ? 1 : 0));
    native::set_text(ctx, out, "is_link", make_int(info.is_link ? 1 : 0));
    return make_obj(out);
}

value n_stat(native_context& ctx, const value* args, std::size_t) {
    require_fs_read(ctx, "fs_stat");
    const std::string path = want_text(ctx, args[0], "fs_stat");
    fsx::file_info info;
    std::error_code ec;
    if (!fsx::stat_path(path, true, info, ec)) {
        fail(ctx, "fs_stat", ec);
    }
    return info_map(ctx, info);
}

value n_lstat(native_context& ctx, const value* args, std::size_t) {
    require_fs_read(ctx, "fs_lstat");
    const std::string path = want_text(ctx, args[0], "fs_lstat");
    fsx::file_info info;
    std::error_code ec;
    if (!fsx::stat_path(path, false, info, ec)) {
        fail(ctx, "fs_lstat", ec);
    }
    return info_map(ctx, info);
}

value n_list(native_context& ctx, const value* args, std::size_t) {
    require_fs_read(ctx, "fs_list");
    const std::string path = want_text(ctx, args[0], "fs_list");
    std::error_code ec;
    const std::vector<std::string> names = fsx::list_dir(path, ec);
    if (ec) {
        fail(ctx, "fs_list", ec);
    }
    return native::list_of_text(ctx, names);
}

value n_walk(native_context& ctx, const value* args, std::size_t) {
    require_fs_read(ctx, "fs_walk");
    const std::string path = want_text(ctx, args[0], "fs_walk");
    std::error_code ec;
    const std::vector<std::string> names = fsx::walk_tree(path, ec);
    if (ec) {
        fail(ctx, "fs_walk", ec);
    }
    return native::list_of_text(ctx, names);
}

value n_mkdir(native_context& ctx, const value* args, std::size_t) {
    require_fs_write(ctx, "fs_mkdir");
    const std::string path = want_text(ctx, args[0], "fs_mkdir");
    std::error_code ec;
    if (::mkdir(path.c_str(), 0755) != 0) {
        ec = std::error_code(errno, std::generic_category());
        fail(ctx, "fs_mkdir", ec);
    }
    return null_value;
}

value n_mkdir_all(native_context& ctx, const value* args, std::size_t) {
    require_fs_write(ctx, "fs_mkdir_all");
    const std::string path = want_text(ctx, args[0], "fs_mkdir_all");
    std::error_code ec;
    if (!fsx::make_dirs(path, ec)) {
        fail(ctx, "fs_mkdir_all", ec);
    }
    return null_value;
}

value n_remove(native_context& ctx, const value* args, std::size_t) {
    require_fs_write(ctx, "fs_remove");
    const std::string path = want_text(ctx, args[0], "fs_remove");
    std::error_code ec;
    if (!fsx::remove_one(path, ec)) {
        fail(ctx, "fs_remove", ec);
    }
    return null_value;
}

value n_remove_all(native_context& ctx, const value* args, std::size_t) {
    require_fs_write(ctx, "fs_remove_all");
    const std::string path = want_text(ctx, args[0], "fs_remove_all");
    std::error_code ec;
    if (!fsx::remove_tree(path, ec)) {
        fail(ctx, "fs_remove_all", ec);
    }
    return null_value;
}

value n_rename(native_context& ctx, const value* args, std::size_t) {
    require_fs_write(ctx, "fs_rename");
    const std::string from = want_text(ctx, args[0], "fs_rename");
    const std::string to = want_text(ctx, args[1], "fs_rename");
    if (::rename(from.c_str(), to.c_str()) != 0) {
        fail(ctx, "fs_rename",
             std::error_code(errno, std::generic_category()));
    }
    return null_value;
}

value n_copy(native_context& ctx, const value* args, std::size_t) {
    require_fs_write(ctx, "fs_copy");
    const std::string from = want_text(ctx, args[0], "fs_copy");
    const std::string to = want_text(ctx, args[1], "fs_copy");
    std::error_code ec;
    if (!fsx::copy_file(from, to, ec)) {
        fail(ctx, "fs_copy", ec);
    }
    return null_value;
}

value n_copy_all(native_context& ctx, const value* args, std::size_t) {
    require_fs_write(ctx, "fs_copy_all");
    const std::string from = want_text(ctx, args[0], "fs_copy_all");
    const std::string to = want_text(ctx, args[1], "fs_copy_all");
    std::error_code ec;
    if (!fsx::copy_tree(from, to, ec)) {
        fail(ctx, "fs_copy_all", ec);
    }
    return null_value;
}

value n_read_bytes(native_context& ctx, const value* args, std::size_t) {
    require_fs_read(ctx, "fs_read_bytes");
    const std::string path = want_text(ctx, args[0], "fs_read_bytes");
    std::string bytes;
    std::error_code ec;
    if (!fsx::read_file(path, bytes, read_limit, ec)) {
        fail(ctx, "fs_read_bytes", ec);
    }
    return text(ctx, bytes);
}

value n_write_bytes(native_context& ctx, const value* args, std::size_t) {
    require_fs_write(ctx, "fs_write_bytes");
    const std::string path = want_text(ctx, args[0], "fs_write_bytes");
    const std::string bytes = want_text(ctx, args[1], "fs_write_bytes");
    std::error_code ec;
    if (!fsx::write_file(path, bytes, false, ec)) {
        fail(ctx, "fs_write_bytes", ec);
    }
    return null_value;
}

value n_append_bytes(native_context& ctx, const value* args, std::size_t) {
    require_fs_write(ctx, "fs_append_bytes");
    const std::string path = want_text(ctx, args[0], "fs_append_bytes");
    const std::string bytes = want_text(ctx, args[1], "fs_append_bytes");
    std::error_code ec;
    if (!fsx::write_file(path, bytes, true, ec)) {
        fail(ctx, "fs_append_bytes", ec);
    }
    return null_value;
}

value n_realpath(native_context& ctx, const value* args, std::size_t) {
    require_fs_read(ctx, "fs_realpath");
    const std::string path = want_text(ctx, args[0], "fs_realpath");
    char* resolved = ::realpath(path.c_str(), nullptr);
    if (resolved == nullptr) {
        fail(ctx, "fs_realpath",
             std::error_code(errno, std::generic_category()));
    }
    const std::string out(resolved);
    ::free(resolved);
    return text(ctx, out);
}

value n_symlink(native_context& ctx, const value* args, std::size_t) {
    require_fs_write(ctx, "fs_symlink");
    const std::string target = want_text(ctx, args[0], "fs_symlink");
    const std::string link = want_text(ctx, args[1], "fs_symlink");
    if (::symlink(target.c_str(), link.c_str()) != 0) {
        fail(ctx, "fs_symlink",
             std::error_code(errno, std::generic_category()));
    }
    return null_value;
}

value n_readlink(native_context& ctx, const value* args, std::size_t) {
    require_fs_read(ctx, "fs_readlink");
    const std::string path = want_text(ctx, args[0], "fs_readlink");
    std::vector<char> buffer(4096);
    constexpr std::size_t max_link = 1u * 1024u * 1024u;
    while (true) {
        const ssize_t got =
            ::readlink(path.c_str(), buffer.data(), buffer.size());
        if (got < 0) {
            fail(ctx, "fs_readlink",
                 std::error_code(errno, std::generic_category()));
        }
        if (static_cast<std::size_t>(got) < buffer.size()) {
            return text(ctx, std::string(buffer.data(),
                                         static_cast<std::size_t>(got)));
        }
        if (buffer.size() >= max_link) {
            throw vm_error("fs_readlink: link target is too large", ctx.pc);
        }
        const std::size_t next = buffer.size() < max_link / 2
                                     ? buffer.size() * 2
                                     : max_link;
        buffer.resize(next);
    }
}

value n_chmod(native_context& ctx, const value* args, std::size_t) {
    require_fs_write(ctx, "fs_chmod");
    const std::string path = want_text(ctx, args[0], "fs_chmod");
    const std::int64_t mode = want_int(ctx, args[1], "fs_chmod");
    if (mode < 0 || mode > 07777) {
        throw vm_error("fs_chmod expects a mode from 0 to 07777", ctx.pc);
    }
    if (::chmod(path.c_str(), static_cast<mode_t>(mode)) != 0) {
        fail(ctx, "fs_chmod",
             std::error_code(errno, std::generic_category()));
    }
    return null_value;
}

value n_temp_dir(native_context& ctx, const value*, std::size_t) {
    require_fs_write(ctx, "fs_temp_dir");
    std::error_code ec;
    const std::string path = fsx::temp_dir(ec, ctx.allow_env);
    if (ec) {
        fail(ctx, "fs_temp_dir", ec);
    }
    return text(ctx, path);
}

value n_temp_file(native_context& ctx, const value*, std::size_t) {
    require_fs_write(ctx, "fs_temp_file");
    std::error_code ec;
    const std::string path = fsx::temp_file(ec, ctx.allow_env);
    if (ec) {
        fail(ctx, "fs_temp_file", ec);
    }
    return text(ctx, path);
}

value n_touch(native_context& ctx, const value* args, std::size_t) {
    require_fs_write(ctx, "fs_touch");
    const std::string path = want_text(ctx, args[0], "fs_touch");
    std::error_code ec;
    if (!fsx::touch(path, ec)) {
        fail(ctx, "fs_touch", ec);
    }
    return null_value;
}

} // namespace

const native_entry fs_native_table[] = {
    {"fs_stat", 1, n_stat},
    {"fs_lstat", 1, n_lstat},
    {"fs_list", 1, n_list},
    {"fs_walk", 1, n_walk},
    {"fs_mkdir", 1, n_mkdir},
    {"fs_mkdir_all", 1, n_mkdir_all},
    {"fs_remove", 1, n_remove},
    {"fs_remove_all", 1, n_remove_all},
    {"fs_rename", 2, n_rename},
    {"fs_copy", 2, n_copy},
    {"fs_copy_all", 2, n_copy_all},
    {"fs_read_bytes", 1, n_read_bytes},
    {"fs_write_bytes", 2, n_write_bytes},
    {"fs_append_bytes", 2, n_append_bytes},
    {"fs_realpath", 1, n_realpath},
    {"fs_symlink", 2, n_symlink},
    {"fs_readlink", 1, n_readlink},
    {"fs_chmod", 2, n_chmod},
    {"fs_temp_dir", 0, n_temp_dir},
    {"fs_temp_file", 0, n_temp_file},
    {"fs_touch", 1, n_touch},
};

const std::size_t fs_native_count =
    sizeof(fs_native_table) / sizeof(fs_native_table[0]);

} // namespace virex
