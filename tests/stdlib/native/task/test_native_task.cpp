#include "test_harness.h"

#include "stdlib/native/eval.h"

#include <string>

using native_test::caught_error;
using native_test::eval_error;
using native_test::eval_int;
using native_test::eval_output;

void test_native_task() {
    // the native table is the language surface; these checks exercise the
    // handle validation, the reported state names, and the error map together
    require_eq(eval_int(
                   "fn main() {\n"
                   "  let me = task.self();\n"
                   "  let t = task.spawn(fn (a, b) { return a + b; }, [20, 22], \"adder\");\n"
                   "  let state = task.state(t);\n"
                   "  let result = task.join(t);\n"
                   "  return (me == 0) + (state == \"runnable\") + result;\n"
                   "}\n"),
               44, "spawn, state, and join form a complete round trip");

    require_eq(eval_int(
                   "fn main() {\n"
                   "  let t = task.spawn(fn () { return 5; });\n"
                   "  let first = task.join(t);\n"
                   "  let second = task.join(t);\n"
                   "  return first + second;\n"
                   "}\n"),
               10, "a reaped task keeps its result for a second join");

    require_eq(eval_int(
                   "fn main() {\n"
                   "  let t = task.spawn(fn () { return 8; });\n"
                   "  task.yield();\n"
                   "  return task.result(t);\n"
                   "}\n"),
               8, "result reads a task that finished on its own");

    require_eq(eval_int(
                   "fn main() {\n"
                   "  let ch = channel.new();\n"
                   "  let t = task.spawn(fn () { return channel.recv(ch); });\n"
                   "  task.yield();\n"
                   "  let parked = task.state(t);\n"
                   "  channel.send(ch, 3);\n"
                   "  return (parked == \"blocked\") + task.join(t);\n"
                   "}\n"),
               4, "a task waiting on a channel reports blocked");

    require_eq(eval_int(
                   "fn main() {\n"
                   "  let t = task.spawn(fn () { task.sleep(100); });\n"
                   "  task.sleep(1);\n"
                   "  let first = task.cancel(t);\n"
                   "  let second = task.cancel(t);\n"
                   "  let kind = \"\";\n"
                   "  try { task.join(t); } catch (e) { kind = error.kind(e); }\n"
                   "  let s = task.stats();\n"
                   "  return (first == 1) + (second == 0) + (kind == \"task\")\n"
                   "    + (get(s, \"cancelled\") == 1);\n"
                   "}\n"),
               4, "cancel is one shot and turns join into a task error");

    require_eq(eval_int(
                   "fn main() {\n"
                   "  let t = task.spawn(fn () { return 1; });\n"
                   "  task.join(t);\n"
                   "  return task.cancel(t);\n"
                   "}\n"),
               0, "a finished task cannot be cancelled");

    require_eq(eval_int(
                   "fn main() {\n"
                   "  let t = task.spawn(fn () { return 1; });\n"
                   "  let none = task.error(t);\n"
                   "  task.join(t);\n"
                   "  let after = task.error(t);\n"
                   "  return (none == null) + (after == null);\n"
                   "}\n"),
               2, "error is null until a task actually fails");

    require_eq(eval_int(
                   "fn boom() { throw \"bad\"; }\n"
                   "fn main() {\n"
                   "  let t = task.spawn(boom, [], \"named\");\n"
                   "  let join_kind = \"\";\n"
                   "  let join_name = \"\";\n"
                   "  let text = \"\";\n"
                   "  try {\n"
                   "    task.join(t);\n"
                   "  } catch (e) {\n"
                   "    join_kind = error.kind(e);\n"
                   "    join_name = error.name(e);\n"
                   "    text = error.message(e);\n"
                   "  }\n"
                   "  let info = task.error(t);\n"
                   "  return (join_kind == \"task\") + (join_name == \"task_join\")\n"
                   "    + (index_of(text, \"named\") >= 0)\n"
                   "    + (get(info, \"kind\") == \"exception\")\n"
                   "    + (get(info, \"name\") == \"runtime\")\n"
                   "    + (get(info, \"pc\") >= 0) + (get(info, \"fatal\") == 0)\n"
                   "    + (get(info, \"code\") == 0)\n"
                   "    + (index_of(get(info, \"message\"), \"bad\") >= 0);\n"
                   "}\n"),
               9, "a failed task keeps every classified error field");

    require_eq(eval_int(
                   "fn boom() { throw \"bad\"; }\n"
                   "fn main() {\n"
                   "  let t = task.spawn(boom);\n"
                   "  task.yield();\n"
                   "  let kind = \"\";\n"
                   "  let name = \"\";\n"
                   "  try { task.result(t); } catch (e) {\n"
                   "    kind = error.kind(e);\n"
                   "    name = error.name(e);\n"
                   "  }\n"
                   "  return (kind == \"task\") + (name == \"task_result\");\n"
                   "}\n"),
               2, "result rethrows a failed task as a task error");

    require_eq(eval_int(
                   "fn main() {\n"
                   "  let t = task.spawn(fn () { task.yield(); return 1; });\n"
                   "  task.yield();\n"
                   "  task.join(t);\n"
                   "  let s = task.stats();\n"
                   "  return (get(s, \"spawned\") == 1) + (get(s, \"completed\") == 1)\n"
                   "    + (get(s, \"failed\") == 0) + (get(s, \"total\") == 2)\n"
                   "    + (get(s, \"yields\") == 2) + (get(s, \"current\") == 0);\n"
                   "}\n"),
               6, "stats describe spawns, completions, yields, and the running task");

    require_eq(eval_int(
                   "fn main() {\n"
                   "  let ch = channel.new();\n"
                   "  let t = task.spawn(fn () { return channel.recv(ch); });\n"
                   "  task.yield();\n"
                   "  let live = get(task.stats(), \"live\");\n"
                   "  channel.send(ch, 1);\n"
                   "  task.join(t);\n"
                   "  let after = get(task.stats(), \"live\");\n"
                   "  return (live == 2) + (after == 1);\n"
                   "}\n"),
               2, "live counts only tasks that have not finished");

    require_eq(eval_int(
                   "fn main() {\n"
                   "  let bad = 0;\n"
                   "  try { task.join(99); } catch (e) { bad += error.kind(e) == \"handle\"; }\n"
                   "  try { task.result(99); } catch (e) { bad += error.kind(e) == \"handle\"; }\n"
                   "  try { task.cancel(99); } catch (e) { bad += error.kind(e) == \"handle\"; }\n"
                   "  try { task.state(99); } catch (e) { bad += error.kind(e) == \"handle\"; }\n"
                   "  try { task.failed(99); } catch (e) { bad += error.kind(e) == \"handle\"; }\n"
                   "  try { task.finished(99); } catch (e) { bad += error.kind(e) == \"handle\"; }\n"
                   "  try { task.error(99); } catch (e) { bad += error.kind(e) == \"handle\"; }\n"
                   "  return bad;\n"
                   "}\n"),
               7, "every task query rejects an unknown handle");

    require_eq(eval_int(
                   "fn main() {\n"
                   "  try { task.join(0); } catch (e) {\n"
                   "    return (error.kind(e) == \"task\") + (error.name(e) == \"task_join\");\n"
                   "  }\n"
                   "  return 0;\n"
                   "}\n"),
               2, "the entry task cannot be joined");

    require_eq(eval_int(
                   "fn main() {\n"
                   "  let t = task.spawn(fn () {\n"
                   "    try { task.join(task.self()); } catch (e) {\n"
                   "      return (error.kind(e) == \"task\") + (error.name(e) == \"task_join\");\n"
                   "    }\n"
                   "    return 0;\n"
                   "  });\n"
                   "  return task.join(t);\n"
                   "}\n"),
               2, "a task cannot join itself");

    require_eq(eval_int(
                   "fn main() {\n"
                   "  let t = task.spawn(fn () { return task.self(); });\n"
                   "  let child = task.join(t);\n"
                   "  return (child != 0) + (child != task.self());\n"
                   "}\n"),
               2, "each task owns a distinct id");

    require_str(eval_output(
                    "fn main() {\n"
                    "  let t = task.spawn(fn () { task.sleep(20); });\n"
                    "  print(task.finished(t));\n"
                    "  task.sleep(30);\n"
                    "  print(task.finished(t));\n"
                    "  task.join(t);\n"
                    "}\n"),
                "0\n1\n", "finished flips exactly once the task stops");

    caught_error spawn_type = eval_error(
        "fn main() { return task.spawn(1); }");
    require_str(spawn_type.kind, "type",
                "spawn rejects a non callable value");
    require_str(spawn_type.name, "task_spawn",
                "the callable error names task_spawn");

    caught_error args_type = eval_error(
        "fn main() { return task.spawn(fn () { return 1; }, 1); }");
    require_str(args_type.kind, "type",
                "spawn rejects a non list argument vector");

    caught_error name_type = eval_error(
        "fn main() { return task.spawn(fn () { return 1; }, [], 5); }");
    require_str(name_type.kind, "type",
                "spawn rejects a non string task name");

    caught_error sleep_type = eval_error(
        "fn main() { task.sleep(1.5); }");
    require_str(sleep_type.kind, "type",
                "sleep rejects a fractional duration");

    caught_error sleep_range = eval_error(
        "fn main() { task.sleep(-5); }");
    require_str(sleep_range.kind, "range",
                "sleep rejects a negative duration");
    require_str(sleep_range.name, "task_sleep",
                "the sleep range error names task_sleep");

    caught_error join_root = eval_error(
        "fn main() { task.join(task.self()); }");
    require_str(join_root.kind, "task",
                "an uncaught self join is a task error");
    require_str(join_root.name, "task_join",
                "an uncaught self join names task_join");
}
