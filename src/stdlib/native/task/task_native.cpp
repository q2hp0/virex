#include "stdlib/native/task/task_native.h"

#include "common/error.h"
#include "gc/heap/heap.h"
#include "stdlib/native/task/task_util.h"

#include <cstdint>
#include <string>
#include <vector>

namespace virex {

namespace {

using task_detail::boolean;
using task_detail::handle_of;
using task_detail::put_bool;
using task_detail::put_int;
using task_detail::put_text;
using task_detail::runtime_of;
using task_detail::text;

value n_spawn(native_context& ctx, const value* args, std::size_t argc) {
    task_runtime& runtime = runtime_of(ctx, "task_spawn");
    if (ctx.h.object_of(args[0]) == nullptr ||
        ctx.h.object_of(args[0])->kind != obj_kind::closure) {
        throw vm_error("task_spawn expects a function", ctx.pc, "type",
                       "task_spawn");
    }

    std::vector<value> items;
    if (argc > 1 && !is_null(args[1])) {
        object_header* list = native::want_list(ctx, args[1],
                                                "task_spawn arguments");
        items.reserve(list->length);
        for (std::uint32_t i = 0; i < list->length; ++i) {
            items.push_back(list_data(list)[i]);
        }
    }
    const std::string name =
        argc > 2 && !is_null(args[2])
            ? native::want_text(ctx, args[2], "task_spawn name")
            : std::string();
    return make_int(runtime.spawn(args[0], items, name));
}

value n_yield(native_context& ctx, const value*, std::size_t) {
    runtime_of(ctx, "task_yield").yield(ctx.pc);
    return null_value;
}

value n_join(native_context& ctx, const value* args, std::size_t) {
    task_runtime& runtime = runtime_of(ctx, "task_join");
    const std::int64_t id = handle_of(ctx, args[0], "task_join");
    return runtime.join(id, ctx.pc);
}

value n_self(native_context& ctx, const value*, std::size_t) {
    task_runtime& runtime = runtime_of(ctx, "task_self");
    return make_int(runtime.self());
}

value n_state(native_context& ctx, const value* args, std::size_t) {
    task_runtime& runtime = runtime_of(ctx, "task_state");
    const std::int64_t id = handle_of(ctx, args[0], "task_state");
    return text(ctx, runtime.state_of(id, ctx.pc));
}

value n_result(native_context& ctx, const value* args, std::size_t) {
    task_runtime& runtime = runtime_of(ctx, "task_result");
    const std::int64_t id = handle_of(ctx, args[0], "task_result");
    return runtime.result_of(id, ctx.pc);
}

value n_failed(native_context& ctx, const value* args, std::size_t) {
    task_runtime& runtime = runtime_of(ctx, "task_failed");
    const std::int64_t id = handle_of(ctx, args[0], "task_failed");
    return boolean(runtime.failed(id, ctx.pc));
}

value n_finished(native_context& ctx, const value* args, std::size_t) {
    task_runtime& runtime = runtime_of(ctx, "task_finished");
    const std::int64_t id = handle_of(ctx, args[0], "task_finished");
    return boolean(runtime.finished(id, ctx.pc));
}

value n_error(native_context& ctx, const value* args, std::size_t) {
    task_runtime& runtime = runtime_of(ctx, "task_error");
    const std::int64_t id = handle_of(ctx, args[0], "task_error");
    task_error_info info;
    if (!runtime.error_of(id, info, ctx.pc)) {
        return null_value;
    }
    object_header* map = ctx.h.alloc_map();
    put_text(ctx, map, "message", info.message);
    put_text(ctx, map, "kind", info.kind);
    put_text(ctx, map, "name", info.name);
    put_int(ctx, map, "code", info.code);
    put_int(ctx, map, "pc", static_cast<std::int64_t>(info.pc));
    put_bool(ctx, map, "fatal", info.fatal);
    return make_obj(map);
}

value n_cancel(native_context& ctx, const value* args, std::size_t) {
    task_runtime& runtime = runtime_of(ctx, "task_cancel");
    const std::int64_t id = handle_of(ctx, args[0], "task_cancel");
    return boolean(runtime.cancel(id, ctx.pc));
}

value n_sleep(native_context& ctx, const value* args, std::size_t) {
    task_runtime& runtime = runtime_of(ctx, "task_sleep");
    const std::int64_t delay = native::want_int(ctx, args[0], "task_sleep");
    runtime.sleep(delay, ctx.pc);
    return null_value;
}

value n_stats(native_context& ctx, const value*, std::size_t) {
    task_runtime& runtime = runtime_of(ctx, "task_stats");
    const task_stats_snapshot stats = runtime.stats();
    object_header* map = ctx.h.alloc_map();
    put_int(ctx, map, "spawned", static_cast<std::int64_t>(stats.spawned));
    put_int(ctx, map, "completed",
            static_cast<std::int64_t>(stats.completed));
    put_int(ctx, map, "failed", static_cast<std::int64_t>(stats.failed));
    put_int(ctx, map, "cancelled",
            static_cast<std::int64_t>(stats.cancelled));
    put_int(ctx, map, "yields", static_cast<std::int64_t>(stats.yields));
    put_int(ctx, map, "switches", static_cast<std::int64_t>(stats.switches));
    put_int(ctx, map, "channels", static_cast<std::int64_t>(stats.channels));
    put_int(ctx, map, "sends", static_cast<std::int64_t>(stats.sends));
    put_int(ctx, map, "receives",
            static_cast<std::int64_t>(stats.receives));
    put_int(ctx, map, "current", stats.current);
    put_int(ctx, map, "live", static_cast<std::int64_t>(stats.live));
    put_int(ctx, map, "total", static_cast<std::int64_t>(stats.total));
    return make_obj(map);
}

} // namespace

const native_entry task_native_table[] = {
    {"task_spawn", 1, n_spawn, 1, 3},
    {"task_yield", 0, n_yield},
    {"task_join", 1, n_join},
    {"task_self", 0, n_self},
    {"task_state", 1, n_state},
    {"task_result", 1, n_result},
    {"task_failed", 1, n_failed},
    {"task_finished", 1, n_finished},
    {"task_error", 1, n_error},
    {"task_cancel", 1, n_cancel},
    {"task_sleep", 1, n_sleep},
    {"task_stats", 0, n_stats},
};

const std::size_t task_native_count =
    sizeof(task_native_table) / sizeof(task_native_table[0]);

} // namespace virex
