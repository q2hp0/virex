#include "stdlib/native/path/path_native.h"

#include "common/error.h"
#include "gc/heap/heap.h"

#include <filesystem>
#include <string>

namespace virex {

namespace {

namespace fs = std::filesystem;

std::string want_text(native_context& ctx, value v, const char* what) {
    object_header* o = ctx.h.object_of(v);
    if (o == nullptr || o->kind != obj_kind::string) {
        throw vm_error(std::string(what) + " expects a string", ctx.pc);
    }
    return std::string(string_data(o), o->length);
}

value make_text(native_context& ctx, const std::string& text) {
    return make_obj(ctx.h.alloc_string(text.data(), text.size()));
}

value n_path_join(native_context& ctx, const value* args, std::size_t argc) {
    // let filesystem::path handle the separators; gluing strings together and hoping is not a path strategy
    fs::path out;
    for (std::size_t i = 0; i < argc; ++i) {
        out /= want_text(ctx, args[i], "path_join");
    }
    return make_text(ctx, out.string());
}

value n_basename(native_context& ctx, const value* args, std::size_t) {
    return make_text(
        ctx, fs::path(want_text(ctx, args[0], "basename")).filename().string());
}

value n_dirname(native_context& ctx, const value* args, std::size_t) {
    std::string parent =
        fs::path(want_text(ctx, args[0], "dirname")).parent_path().string();
    return make_text(ctx, parent.empty() ? "." : parent);
}

value n_extension(native_context& ctx, const value* args, std::size_t) {
    return make_text(
        ctx, fs::path(want_text(ctx, args[0], "extension")).extension().string());
}

value n_stem(native_context& ctx, const value* args, std::size_t) {
    return make_text(
        ctx, fs::path(want_text(ctx, args[0], "stem")).stem().string());
}

value n_normalize_path(native_context& ctx, const value* args, std::size_t) {
    return make_text(
        ctx, fs::path(want_text(ctx, args[0], "normalize_path"))
                 .lexically_normal()
                 .string());
}

value n_cwd(native_context& ctx, const value*, std::size_t) {
    if (!ctx.allow_fs_read) {
        throw vm_error("cwd is disabled by sandbox policy", ctx.pc, "security");
    }
    std::error_code ec;
    fs::path here = fs::current_path(ec);
    if (ec) {
        throw vm_error("cwd: cannot read the working directory", ctx.pc);
    }
    return make_text(ctx, here.string());
}

value n_mkdir(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_fs_write) {
        throw vm_error("mkdir is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    std::string path = want_text(ctx, args[0], "mkdir");
    std::error_code ec;
    fs::create_directories(path, ec);
    return make_bool(!ec);
}

value n_remove_dir(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_fs_write) {
        throw vm_error("remove_dir is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    std::string path = want_text(ctx, args[0], "remove_dir");
    std::error_code ec;
    bool removed = fs::remove(path, ec);
    return make_bool(removed && !ec);
}

value n_rename_file(native_context& ctx, const value* args, std::size_t) {
    if (!ctx.allow_fs_write) {
        throw vm_error("rename_file is disabled by sandbox policy", ctx.pc,
                       "security");
    }
    std::string from = want_text(ctx, args[0], "rename_file");
    std::string to = want_text(ctx, args[1], "rename_file");
    std::error_code ec;
    fs::rename(from, to, ec);
    return make_bool(!ec);
}

} // namespace

const native_entry path_native_table[] = {
    {"path_join", 2, n_path_join, 1, 16},
    {"basename", 1, n_basename},
    {"dirname", 1, n_dirname},
    {"extension", 1, n_extension},
    {"stem", 1, n_stem},
    {"normalize_path", 1, n_normalize_path},
    {"cwd", 0, n_cwd},
    {"mkdir", 1, n_mkdir},
    {"remove_dir", 1, n_remove_dir},
    {"rename_file", 2, n_rename_file},
};

const std::size_t path_native_count =
    sizeof(path_native_table) / sizeof(path_native_table[0]);

} // namespace virex
