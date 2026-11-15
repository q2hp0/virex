#include "stdlib/native/compress/compress_native.h"

#include "stdlib/native/compress/compress.h"
#include "stdlib/native/native_util.h"

#include <cstddef>
#include <string>

namespace virex {

namespace {

using native::text;
using native::want_int;
using native::want_text;

constexpr int default_level = 6;

int read_level(native_context& ctx, const value* args, std::size_t argc,
               const char* what) {
    if (argc < 2) {
        return default_level;
    }
    const std::int64_t level = want_int(ctx, args[1], what);
    if (level < 0 || level > 9) {
        throw vm_error(std::string(what) + ": level must be between 0 and 9",
                       ctx.pc);
    }
    return static_cast<int>(level);
}

std::string read_input(native_context& ctx, const value* args,
                       const char* what) {
    return want_text(ctx, args[0], what);
}

value finish(native_context& ctx, const char* what, const std::string& out,
             const std::string& error) {
    if (!error.empty()) {
        throw vm_error(std::string(what) + ": " + error, ctx.pc);
    }
    return text(ctx, out);
}

value n_deflate(native_context& ctx, const value* args, std::size_t argc) {
    const std::string input = read_input(ctx, args, "compress_deflate");
    const int level = read_level(ctx, args, argc, "compress_deflate");
    std::string out;
    std::string error;
    compressx::deflate(input, level, out, error);
    return finish(ctx, "compress_deflate", out, error);
}

value n_inflate(native_context& ctx, const value* args, std::size_t) {
    const std::string input = read_input(ctx, args, "compress_inflate");
    std::string out;
    std::string error;
    compressx::inflate(input, out, error);
    return finish(ctx, "compress_inflate", out, error);
}

value n_zlib(native_context& ctx, const value* args, std::size_t argc) {
    const std::string input = read_input(ctx, args, "zlib_compress");
    const int level = read_level(ctx, args, argc, "zlib_compress");
    std::string out;
    std::string error;
    compressx::zlib_compress(input, level, out, error);
    return finish(ctx, "zlib_compress", out, error);
}

value n_unzlib(native_context& ctx, const value* args, std::size_t) {
    const std::string input = read_input(ctx, args, "zlib_decompress");
    std::string out;
    std::string error;
    compressx::zlib_decompress(input, out, error);
    return finish(ctx, "zlib_decompress", out, error);
}

value n_gzip(native_context& ctx, const value* args, std::size_t argc) {
    const std::string input = read_input(ctx, args, "gzip_compress");
    const int level = read_level(ctx, args, argc, "gzip_compress");
    std::string out;
    std::string error;
    compressx::gzip_compress(input, level, out, error);
    return finish(ctx, "gzip_compress", out, error);
}

value n_ungzip(native_context& ctx, const value* args, std::size_t) {
    const std::string input = read_input(ctx, args, "gzip_decompress");
    std::string out;
    std::string error;
    compressx::gzip_decompress(input, out, error);
    return finish(ctx, "gzip_decompress", out, error);
}

} // namespace

const native_entry compress_native_table[] = {
    {"compress_deflate", 1, n_deflate, 1, 2},
    {"compress_inflate", 1, n_inflate},
    {"zlib_compress", 1, n_zlib, 1, 2},
    {"zlib_decompress", 1, n_unzlib},
    {"gzip_compress", 1, n_gzip, 1, 2},
    {"gzip_decompress", 1, n_ungzip},
};

const std::size_t compress_native_count =
    sizeof(compress_native_table) / sizeof(compress_native_table[0]);

} // namespace virex
