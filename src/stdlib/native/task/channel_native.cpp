#include "stdlib/native/task/task_native.h"

#include "common/error.h"
#include "gc/heap/heap.h"
#include "stdlib/native/task/task_util.h"

#include <cstdint>
#include <vector>

namespace virex {

namespace {

using task_detail::boolean;
using task_detail::handle_of;
using task_detail::put_bool;
using task_detail::put_int;
using task_detail::runtime_of;

value n_channel_new(native_context& ctx, const value* args,
                    std::size_t argc) {
    task_runtime& runtime = runtime_of(ctx, "channel_new");
    const std::int64_t capacity =
        argc > 0 && !is_null(args[0])
            ? native::want_int(ctx, args[0], "channel_new")
            : 0;
    if (capacity < 0) {
        throw vm_error("channel_new expects a non negative capacity", ctx.pc,
                       "range", "channel_new");
    }
    return make_int(runtime.channel_new(static_cast<std::size_t>(capacity),
                                        ctx.pc));
}

value n_channel_send(native_context& ctx, const value* args, std::size_t) {
    task_runtime& runtime = runtime_of(ctx, "channel_send");
    const std::int64_t id = handle_of(ctx, args[0], "channel_send");
    runtime.channel_send(id, args[1], ctx.pc);
    return null_value;
}

value n_channel_recv(native_context& ctx, const value* args, std::size_t) {
    task_runtime& runtime = runtime_of(ctx, "channel_recv");
    const std::int64_t id = handle_of(ctx, args[0], "channel_recv");
    return runtime.channel_recv(id, ctx.pc);
}

value n_channel_try_send(native_context& ctx, const value* args,
                         std::size_t) {
    task_runtime& runtime = runtime_of(ctx, "channel_try_send");
    const std::int64_t id = handle_of(ctx, args[0], "channel_try_send");
    return boolean(runtime.channel_try_send(id, args[1], ctx.pc));
}

value n_channel_try_recv(native_context& ctx, const value* args,
                         std::size_t) {
    task_runtime& runtime = runtime_of(ctx, "channel_try_recv");
    const std::int64_t id = handle_of(ctx, args[0], "channel_try_recv");
    value found = null_value;
    const bool ok = runtime.channel_try_recv(id, found, ctx.pc);
    object_header* out = ctx.h.alloc_list(2);
    list_data(out)[0] = boolean(ok);
    list_data(out)[1] = ok ? found : null_value;
    return make_obj(out);
}

value n_channel_close(native_context& ctx, const value* args, std::size_t) {
    task_runtime& runtime = runtime_of(ctx, "channel_close");
    const std::int64_t id = handle_of(ctx, args[0], "channel_close");
    runtime.channel_close(id, ctx.pc);
    return null_value;
}

value n_channel_closed(native_context& ctx, const value* args, std::size_t) {
    task_runtime& runtime = runtime_of(ctx, "channel_closed");
    const std::int64_t id = handle_of(ctx, args[0], "channel_closed");
    return boolean(runtime.channel_closed(id, ctx.pc));
}

value n_channel_len(native_context& ctx, const value* args, std::size_t) {
    task_runtime& runtime = runtime_of(ctx, "channel_len");
    const std::int64_t id = handle_of(ctx, args[0], "channel_len");
    return make_int(
        static_cast<std::int64_t>(runtime.channel_len(id, ctx.pc)));
}

value n_channel_capacity(native_context& ctx, const value* args,
                         std::size_t) {
    task_runtime& runtime = runtime_of(ctx, "channel_capacity");
    const std::int64_t id = handle_of(ctx, args[0], "channel_capacity");
    return make_int(
        static_cast<std::int64_t>(runtime.channel_capacity(id, ctx.pc)));
}

value n_channel_info(native_context& ctx, const value* args, std::size_t) {
    task_runtime& runtime = runtime_of(ctx, "channel_info");
    const std::int64_t id = handle_of(ctx, args[0], "channel_info");
    const channel_info info = runtime.channel_description(id, ctx.pc);
    object_header* map = ctx.h.alloc_map();
    put_int(ctx, map, "id", id);
    put_int(ctx, map, "capacity", static_cast<std::int64_t>(info.capacity));
    put_int(ctx, map, "length", static_cast<std::int64_t>(info.length));
    put_bool(ctx, map, "closed", info.closed);
    put_int(ctx, map, "senders", static_cast<std::int64_t>(info.senders));
    put_int(ctx, map, "receivers",
            static_cast<std::int64_t>(info.receivers));
    put_int(ctx, map, "sent", static_cast<std::int64_t>(info.sent));
    put_int(ctx, map, "received", static_cast<std::int64_t>(info.received));
    return make_obj(map);
}

} // namespace

const native_entry channel_native_table[] = {
    {"channel_new", 0, n_channel_new, 0, 1},
    {"channel_send", 2, n_channel_send},
    {"channel_recv", 1, n_channel_recv},
    {"channel_try_send", 2, n_channel_try_send},
    {"channel_try_recv", 1, n_channel_try_recv},
    {"channel_close", 1, n_channel_close},
    {"channel_closed", 1, n_channel_closed},
    {"channel_len", 1, n_channel_len},
    {"channel_capacity", 1, n_channel_capacity},
    {"channel_info", 1, n_channel_info},
};

const std::size_t channel_native_count =
    sizeof(channel_native_table) / sizeof(channel_native_table[0]);

} // namespace virex
