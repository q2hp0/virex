#include "stdlib/native/encoding/base85_native.h"

#include "stdlib/native/encoding/base85.h"
#include "stdlib/native/native_util.h"

#include <string>

namespace virex {

namespace {

using native::text;
using native::want_text;

value n_base85_encode(native_context& ctx, const value* args, std::size_t) {
    return text(ctx, encoding::base85_encode(
                         want_text(ctx, args[0], "base85_encode")));
}

value n_base85_decode(native_context& ctx, const value* args, std::size_t) {
    const std::string source = want_text(ctx, args[0], "base85_decode");
    std::string out;
    if (!encoding::base85_decode(source, out)) {
        throw vm_error("base85_decode: input is not valid ascii85", ctx.pc);
    }
    return text(ctx, out);
}

value n_z85_encode(native_context& ctx, const value* args, std::size_t) {
    const std::string source = want_text(ctx, args[0], "z85_encode");
    std::string out;
    if (!encoding::z85_encode(source, out)) {
        throw vm_error("z85_encode: input length must be a multiple of four",
                       ctx.pc);
    }
    return text(ctx, out);
}

value n_z85_decode(native_context& ctx, const value* args, std::size_t) {
    const std::string source = want_text(ctx, args[0], "z85_decode");
    std::string out;
    if (!encoding::z85_decode(source, out)) {
        throw vm_error("z85_decode: input is not valid z85", ctx.pc);
    }
    return text(ctx, out);
}

} // namespace

const native_entry base85_native_table[] = {
    {"base85_encode", 1, n_base85_encode},
    {"base85_decode", 1, n_base85_decode},
    {"z85_encode", 1, n_z85_encode},
    {"z85_decode", 1, n_z85_decode},
};

const std::size_t base85_native_count =
    sizeof(base85_native_table) / sizeof(base85_native_table[0]);

} // namespace virex
