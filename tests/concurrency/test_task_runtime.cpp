#include "test_harness.h"

#include "common/error.h"
#include "gc/heap/heap.h"
#include "interpreter/vm.h"
#include "lang/lang.h"
#include "stdlib/native/eval.h"

#include <cstdint>
#include <string>

namespace {

// a collection after every few allocations catches a channel buffer or a
// parked receiver that never registered its value as a root
std::int64_t stressed_int(const std::string& src) {
    virex::program p = virex::compile_language(src, "tasktest");
    virex::heap h(1 << 20);
    virex::vm_options o;
    o.jit = false;
    o.gc_stress = true;
    o.gc_threshold = 32;
    virex::vm m(p, h, o);
    return virex::int_of(m.run());
}

} // namespace

void test_task_runtime() {
    using namespace virex;

    require_eq(native_test::eval_int(
                   "fn work(a, b) { return a * 10 + b; }\n"
                   "fn main() {\n"
                   "  let t = task.spawn(work, [4, 2]);\n"
                   "  return task.join(t);\n"
                   "}"),
               42, "spawn passes arguments and join returns the result");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  let t = task.spawn(fn (x) { return x + 1; }, [41]);\n"
                   "  return task.join(t);\n"
                   "}"),
               42, "a closure can be spawned with a captured environment");

    require_str(native_test::eval_output(
                    "fn child() {\n"
                    "  print(\"child one \");\n"
                    "  task.yield();\n"
                    "  print(\"child two \");\n"
                    "}\n"
                    "fn main() {\n"
                    "  let t = task.spawn(child);\n"
                    "  print(\"main one \");\n"
                    "  task.yield();\n"
                    "  print(\"main two \");\n"
                    "  task.join(t);\n"
                    "  print(\"done\");\n"
                    "}"),
                "main one \nchild one \nmain two \nchild two \ndone\n",
                "yield hands the cpu to a peer and resumes in order");

    require_eq(native_test::eval_int(
                   "fn grand() { return 5; }\n"
                   "fn child() {\n"
                   "  let g = task.spawn(grand);\n"
                   "  return task.join(g) + 1;\n"
                   "}\n"
                   "fn main() {\n"
                   "  let t = task.spawn(child);\n"
                   "  return task.join(t);\n"
                   "}"),
               6, "tasks can spawn and join nested tasks");

    require_eq(native_test::eval_int(
                   "var counter = 0;\n"
                   "fn worker() { counter = counter + 1; return counter; }\n"
                   "fn main() {\n"
                   "  let t = task.spawn(worker);\n"
                   "  task.join(t);\n"
                   "  return counter;\n"
                   "}"),
               1, "tasks share the global table");

    require_str(native_test::eval_output(
                    "fn main() {\n"
                    "  let t = task.spawn(fn () { task.sleep(20); return 1; });\n"
                    "  println(task.state(t));\n"
                    "  task.sleep(5);\n"
                    "  println(task.state(t));\n"
                    "  task.join(t);\n"
                    "  println(task.state(t));\n"
                    "}"),
                "runnable\nsleeping\nfinished\n",
                "sleep parks a task and join waits for it");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  let t = task.spawn(fn () { task.sleep(50); return 7; });\n"
                   "  task.sleep(5);\n"
                   "  let asked = task.cancel(t);\n"
                   "  let k = \"\";\n"
                   "  try { task.join(t); } catch (e) { k = error.kind(e); }\n"
                   "  return asked + (k == \"task\");\n"
                   "}"),
               2, "cancel wakes a sleeper and join reports the failure");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  let t = task.spawn(fn () { return 9; });\n"
                   "  let before = task.finished(t);\n"
                   "  let result = task.join(t);\n"
                   "  return before + task.finished(t) + result;\n"
                   "}"),
               10, "finished flips only after the task has run");

    require_eq(native_test::eval_int(
                   "fn boom() { throw \"bad\"; }\n"
                   "fn main() {\n"
                   "  let t = task.spawn(boom, [], \"boomtask\");\n"
                   "  let k = \"\";\n"
                   "  try { task.join(t); } catch (e) { k = error.kind(e); }\n"
                   "  let info = task.error(t);\n"
                   "  let name = get(info, \"name\");\n"
                   "  return task.failed(t) + (k == \"task\") + (name == \"runtime\");\n"
                   "}"),
               3, "a failed task is catchable and keeps its error");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  let t = task.spawn(fn () { return 3; });\n"
                   "  let k = \"\";\n"
                   "  try { task.result(t); } catch (e) { k = error.kind(e); }\n"
                   "  task.join(t);\n"
                   "  return (k == \"task\") + task.result(t);\n"
                   "}"),
               4, "result refuses an unfinished task and reads a finished one");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  let me = task.self();\n"
                   "  let t = task.spawn(fn () { return task.self(); });\n"
                   "  let child = task.join(t);\n"
                   "  return (me == 0) + (child > 0) + (child != me);\n"
                   "}"),
               3, "self reports the running task id");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  let t = task.spawn(fn () { return 1; });\n"
                   "  task.join(t);\n"
                   "  let t2 = task.spawn(fn () { return 2; });\n"
                   "  task.join(t2);\n"
                   "  let s = task.stats();\n"
                   "  return (get(s, \"spawned\") == 2) + (get(s, \"completed\") == 2)\n"
                   "    + (get(s, \"current\") == 0) + (get(s, \"total\") == 3);\n"
                   "}"),
               4, "stats count spawns and completions");

    // the list lives on a suspended task stack while the entry task allocates
    // enough to force collections. a missing stack root would corrupt it.
    require_eq(stressed_int(
                   "fn child() {\n"
                   "  let xs = [1, 2, 3, 4];\n"
                   "  task.yield();\n"
                   "  return xs[0] + xs[3];\n"
                   "}\n"
                   "fn main() {\n"
                   "  let t = task.spawn(child);\n"
                   "  task.yield();\n"
                   "  let i = 0;\n"
                   "  let keep = [];\n"
                   "  while (i < 120) { push(keep, \"junk\" + str(i)); i += 1; }\n"
                   "  return task.join(t);\n"
                   "}"),
               5, "a suspended task stack survives collection");

    // the value waits in the task record because the sender blocked on an
    // unbuffered channel and the receiver only arrives after allocating
    require_eq(stressed_int(
                   "fn sender(ch) {\n"
                   "  channel.send(ch, [40, 2]);\n"
                   "  return 0;\n"
                   "}\n"
                   "fn main() {\n"
                   "  let ch = channel.new(0);\n"
                   "  let t = task.spawn(sender, [ch]);\n"
                   "  task.yield();\n"
                   "  let i = 0;\n"
                   "  while (i < 120) { let s = \"hold\" + str(i); i += 1; }\n"
                   "  let got = channel.recv(ch);\n"
                   "  task.join(t);\n"
                   "  return got[0] + got[1];\n"
                   "}"),
               42, "a blocked sender keeps its value alive");

    require_eq(native_test::eval_int(
                   "var ch = channel.new(0);\n"
                   "fn main() {\n"
                   "  let t = task.spawn(fn () { return 1; });\n"
                   "  task.join(t);\n"
                   "  return channel.len(ch);\n"
                   "}"),
               0, "channels are values that survive across frames");

    native_test::caught_error unknown = native_test::eval_error(
        "fn main() { return task.state(99); }");
    require_str(unknown.kind, "handle", "an unknown task handle is a handle error");
    require_str(unknown.name, "task", "the handle error names the module");

    native_test::caught_error deadlock = native_test::eval_error(
        "fn main() {\n"
        "  let ch = channel.new(0);\n"
        "  return channel.recv(ch);\n"
        "}");
    require_str(deadlock.kind, "deadlock",
                "a lone blocked entry task reports a deadlock");
    require(deadlock.message.find("deadlock") != std::string::npos,
            "the deadlock message explains itself");

    native_test::caught_error join_error = native_test::eval_error(
        "fn boom() { throw \"bad\"; }\n"
        "fn main() {\n"
        "  let t = task.spawn(boom);\n"
        "  task.join(t);\n"
        "}");
    require_str(join_error.kind, "task",
                "an uncaught join failure is a task error");
    require_str(join_error.name, "task_join",
                "the join failure names task_join");
}
