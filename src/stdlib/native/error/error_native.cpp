#include "stdlib/native/error/error_native.h"

#include "errors/error_object.h"
#include "stdlib/native/native_util.h"

#include <limits>
#include <string>

namespace virex {

namespace {

using native::want_int;
using native::want_text;

void require_error(native_context& ctx, value v, const char* what) {
    if (!errors::is_error(ctx.h, v)) {
        throw vm_error(std::string(what) + " expects an error", ctx.pc, "type");
    }
}

value n_make(native_context& ctx, const value* args, std::size_t argc) {
    const std::string message = want_text(ctx, args[0], "error_make");
    const std::string kind =
        argc > 1 ? want_text(ctx, args[1], "error_make") : "user";
    const std::string name =
        argc > 2 ? want_text(ctx, args[2], "error_make") : "user";
    std::int64_t wide = argc > 3 ? want_int(ctx, args[3], "error_make") : 0;
    if (wide < std::numeric_limits<int>::min()) {
        wide = std::numeric_limits<int>::min();
    }
    if (wide > std::numeric_limits<int>::max()) {
        wide = std::numeric_limits<int>::max();
    }
    return errors::make_error(ctx.h, message, kind, name,
                              static_cast<int>(wide), ctx.pc, std::string());
}

value n_is(native_context& ctx, const value* args, std::size_t) {
    return make_int(errors::is_error(ctx.h, args[0]) ? 1 : 0);
}

value n_message(native_context& ctx, const value* args, std::size_t) {
    require_error(ctx, args[0], "error_message");
    return native::text(ctx, errors::text_field(ctx.h, args[0],
                                                errors::message_key));
}

value n_kind(native_context& ctx, const value* args, std::size_t) {
    require_error(ctx, args[0], "error_kind");
    return native::text(ctx, errors::text_field(ctx.h, args[0],
                                                errors::kind_key));
}

value n_name(native_context& ctx, const value* args, std::size_t) {
    require_error(ctx, args[0], "error_name");
    return native::text(ctx, errors::text_field(ctx.h, args[0],
                                                errors::name_key));
}

value n_code(native_context& ctx, const value* args, std::size_t) {
    require_error(ctx, args[0], "error_code");
    return make_int(errors::int_field(ctx.h, args[0], errors::code_key));
}

value n_pc(native_context& ctx, const value* args, std::size_t) {
    require_error(ctx, args[0], "error_pc");
    return make_int(errors::int_field(ctx.h, args[0], errors::pc_key));
}

value n_trace(native_context& ctx, const value* args, std::size_t) {
    require_error(ctx, args[0], "error_trace");
    return native::text(ctx, errors::text_field(ctx.h, args[0],
                                                errors::trace_key));
}

} // namespace

const native_entry error_native_table[] = {
    {"error_make", 1, n_make, 1, 4},
    {"error_is", 1, n_is},
    {"error_message", 1, n_message},
    {"error_kind", 1, n_kind},
    {"error_name", 1, n_name},
    {"error_code", 1, n_code},
    {"error_pc", 1, n_pc},
    {"error_trace", 1, n_trace},
};

const std::size_t error_native_count =
    sizeof(error_native_table) / sizeof(error_native_table[0]);

} // namespace virex
