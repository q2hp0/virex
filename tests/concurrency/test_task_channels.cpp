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
    virex::program p = virex::compile_language(src, "channeltest");
    virex::heap h(1 << 20);
    virex::vm_options o;
    o.jit = false;
    o.gc_stress = true;
    o.gc_threshold = 32;
    virex::vm m(p, h, o);
    return virex::int_of(m.run());
}

} // namespace

void test_task_channels() {
    using namespace virex;

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  let ch = channel.new(4);\n"
                   "  let i = 0;\n"
                   "  while (i < 4) {\n"
                   "    channel.send(ch, i * 3);\n"
                   "    i += 1;\n"
                   "  }\n"
                   "  let folded = 0;\n"
                   "  i = 0;\n"
                   "  while (i < 4) {\n"
                   "    folded = folded * 10 + channel.recv(ch);\n"
                   "    i += 1;\n"
                   "  }\n"
                   "  return folded;\n"
                   "}\n"),
               369, "a buffered channel keeps values in send order");

    require_eq(native_test::eval_int(
                   "fn sender(ch) { channel.send(ch, 21); }\n"
                   "fn main() {\n"
                   "  let ch = channel.new();\n"
                   "  let t = task.spawn(sender, [ch]);\n"
                   "  let got = channel.recv(ch);\n"
                   "  task.join(t);\n"
                   "  return got * 2;\n"
                   "}\n"),
               42, "an unbuffered channel rendezvous with a sender");

    require_eq(native_test::eval_int(
                   "fn producer(ch) {\n"
                   "  let i = 0;\n"
                   "  while (i < 10) {\n"
                   "    channel.send(ch, i);\n"
                   "    i += 1;\n"
                   "  }\n"
                   "  channel.close(ch);\n"
                   "}\n"
                   "fn main() {\n"
                   "  let ch = channel.new(3);\n"
                   "  let t = task.spawn(producer, [ch]);\n"
                   "  let total = 0;\n"
                   "  let done = 0;\n"
                   "  while (done == 0) {\n"
                   "    let got = channel.try_recv(ch);\n"
                   "    if (got[0] == 1) {\n"
                   "      total += got[1];\n"
                   "    } else if (channel.closed(ch) == 1) {\n"
                   "      done = 1;\n"
                   "    } else {\n"
                   "      task.yield();\n"
                   "    }\n"
                   "  }\n"
                   "  task.join(t);\n"
                   "  return total;\n"
                   "}\n"),
               45, "try_recv drains a closing producer without dropping values");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  let ch = channel.new(2);\n"
                   "  let a = channel.try_send(ch, 1);\n"
                   "  let b = channel.try_send(ch, 2);\n"
                   "  let c = channel.try_send(ch, 3);\n"
                   "  return (a == 1) + (b == 1) + (c == 0) + channel.len(ch);\n"
                   "}\n"),
               5, "try_send reports a full buffer instead of blocking");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  let ch = channel.new(1);\n"
                   "  let empty = channel.try_recv(ch);\n"
                   "  let before = (empty[0] == 0) + (empty[1] == null);\n"
                   "  channel.send(ch, 5);\n"
                   "  let filled = channel.try_recv(ch);\n"
                   "  return before + (filled[0] == 1) + filled[1];\n"
                   "}\n"),
               8, "try_recv pairs the flag with the value");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  let ch = channel.new();\n"
                   "  let t = task.spawn(fn () {\n"
                   "    try {\n"
                   "      channel.recv(ch);\n"
                   "      return 0;\n"
                   "    } catch (e) {\n"
                   "      return error.kind(e) == \"channel\";\n"
                   "    }\n"
                   "  });\n"
                   "  task.yield();\n"
                   "  channel.close(ch);\n"
                   "  return task.join(t);\n"
                   "}\n"),
               1, "close wakes a blocked receiver with a channel error");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  let ch = channel.new();\n"
                   "  let t = task.spawn(fn () {\n"
                   "    try {\n"
                   "      channel.send(ch, 1);\n"
                   "      return 0;\n"
                   "    } catch (e) {\n"
                   "      return error.kind(e) == \"channel\";\n"
                   "    }\n"
                   "  });\n"
                   "  task.yield();\n"
                   "  channel.close(ch);\n"
                   "  return task.join(t);\n"
                   "}\n"),
               1, "close wakes a blocked sender with a channel error");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  let ch = channel.new(1);\n"
                   "  channel.close(ch);\n"
                   "  let send_kind = \"\";\n"
                   "  let recv_kind = \"\";\n"
                   "  let try_kind = \"\";\n"
                   "  try { channel.send(ch, 1); } catch (e) { send_kind = error.kind(e); }\n"
                   "  try { channel.recv(ch); } catch (e) { recv_kind = error.kind(e); }\n"
                   "  try { channel.try_send(ch, 1); } catch (e) { try_kind = error.kind(e); }\n"
                   "  let empty = channel.try_recv(ch);\n"
                   "  return (send_kind == \"channel\") + (recv_kind == \"channel\")\n"
                   "    + (try_kind == \"channel\") + (empty[0] == 0);\n"
                   "}\n"),
               4, "a closed channel rejects sends and blocking receives");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  let ch = channel.new(2);\n"
                   "  channel.send(ch, 1);\n"
                   "  channel.send(ch, 2);\n"
                   "  channel.close(ch);\n"
                   "  let a = channel.try_recv(ch);\n"
                   "  let b = channel.try_recv(ch);\n"
                   "  let c = channel.try_recv(ch);\n"
                   "  return (a[1] == 1) + (b[1] == 2) * 10 + (c[0] == 0) * 100;\n"
                   "}\n"),
               111, "close leaves buffered values readable before reporting empty");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  let ch = channel.new(2);\n"
                   "  channel.send(ch, 1);\n"
                   "  channel.send(ch, 2);\n"
                   "  channel.recv(ch);\n"
                   "  let info = channel.info(ch);\n"
                   "  return get(info, \"capacity\") * 1000\n"
                   "    + get(info, \"length\") * 100\n"
                   "    + get(info, \"sent\") * 10\n"
                   "    + get(info, \"received\");\n"
                   "}\n"),
               2121, "channel info reports capacity, depth, and counters");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  let ch = channel.new();\n"
                   "  let t = task.spawn(fn () { channel.send(ch, 1); });\n"
                   "  task.yield();\n"
                   "  let info = channel.info(ch);\n"
                   "  let waiting = get(info, \"senders\") * 10 + get(info, \"receivers\");\n"
                   "  let got = channel.recv(ch);\n"
                   "  task.join(t);\n"
                   "  return waiting + got;\n"
                   "}\n"),
               11, "channel info counts a parked sender");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  let ch = channel.new();\n"
                   "  let t = task.spawn(fn () { return channel.recv(ch); });\n"
                   "  task.yield();\n"
                   "  let info = channel.info(ch);\n"
                   "  let waiting = get(info, \"senders\") * 10 + get(info, \"receivers\");\n"
                   "  channel.send(ch, 7);\n"
                   "  return waiting + task.join(t);\n"
                   "}\n"),
               8, "channel info counts a parked receiver");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  let first = channel.new(1);\n"
                   "  let second = channel.new(1);\n"
                   "  channel.send(first, 10);\n"
                   "  channel.send(second, 20);\n"
                   "  return channel.recv(first) + channel.recv(second);\n"
                   "}\n"),
               30, "separate channels do not share a buffer");

    require_eq(native_test::eval_int(
                   "fn worker(ch, base) {\n"
                   "  let i = 0;\n"
                   "  while (i < 3) {\n"
                   "    channel.send(ch, base + i);\n"
                   "    i += 1;\n"
                   "  }\n"
                   "}\n"
                   "fn main() {\n"
                   "  let ch = channel.new(0);\n"
                   "  let a = task.spawn(worker, [ch, 0]);\n"
                   "  let b = task.spawn(worker, [ch, 10]);\n"
                   "  let c = task.spawn(worker, [ch, 100]);\n"
                   "  let total = 0;\n"
                   "  let i = 0;\n"
                   "  while (i < 9) {\n"
                   "    total += channel.recv(ch);\n"
                   "    i += 1;\n"
                   "  }\n"
                   "  task.join(a);\n"
                   "  task.join(b);\n"
                   "  task.join(c);\n"
                   "  return total;\n"
                   "}\n"),
               339, "several producers can rendezvous on one channel");

    require_eq(native_test::eval_int(
                   "fn producer(ch) {\n"
                   "  let i = 0;\n"
                   "  while (i < 5) {\n"
                   "    channel.send(ch, i);\n"
                   "    i += 1;\n"
                   "  }\n"
                   "  channel.close(ch);\n"
                   "}\n"
                   "fn main() {\n"
                   "  let ch = channel.new(1);\n"
                   "  let t = task.spawn(producer, [ch]);\n"
                   "  let total = 0;\n"
                   "  let done = 0;\n"
                   "  while (done == 0) {\n"
                   "    let got = channel.try_recv(ch);\n"
                   "    if (got[0] == 1) {\n"
                   "      total += got[1];\n"
                   "    } else if (channel.closed(ch) == 1) {\n"
                   "      done = 1;\n"
                   "    } else {\n"
                   "      task.yield();\n"
                   "    }\n"
                   "  }\n"
                   "  task.join(t);\n"
                   "  return total;\n"
                   "}\n"),
               10, "a receive refills a shallow buffer from a parked sender");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  let ch = channel.new(3);\n"
                   "  println(channel.closed(ch));\n"
                   "  channel.close(ch);\n"
                   "  channel.close(ch);\n"
                   "  return channel.closed(ch) + channel.len(ch);\n"
                   "}\n"),
               1, "close is idempotent and leaves the buffer empty");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  let ch = channel.new(1);\n"
                   "  channel.send(ch, 1);\n"
                   "  channel.recv(ch);\n"
                   "  let s = task.stats();\n"
                   "  return get(s, \"channels\") + get(s, \"sends\")\n"
                   "    + get(s, \"receives\");\n"
                   "}\n"),
               3, "channel traffic reaches the runtime stats");

    require_eq(stressed_int(
                   "fn main() {\n"
                   "  let ch = channel.new(4);\n"
                   "  channel.send(ch, \"item0\");\n"
                   "  channel.send(ch, \"item1\");\n"
                   "  channel.send(ch, \"item2\");\n"
                   "  let i = 0;\n"
                   "  while (i < 200) {\n"
                   "    let junk = \"j\" + str(i);\n"
                   "    i += 1;\n"
                   "  }\n"
                   "  let a = channel.recv(ch);\n"
                   "  let b = channel.recv(ch);\n"
                   "  let c = channel.recv(ch);\n"
                   "  return (a == \"item0\") + (b == \"item1\") + (c == \"item2\");\n"
                   "}\n"),
               3, "a channel buffer keeps its values alive across collection");

    require_eq(stressed_int(
                   "fn main() {\n"
                   "  let ch = channel.new();\n"
                   "  let t = task.spawn(fn () { return channel.recv(ch); });\n"
                   "  task.yield();\n"
                   "  let i = 0;\n"
                   "  while (i < 200) {\n"
                   "    let junk = \"hold\" + str(i);\n"
                   "    i += 1;\n"
                   "  }\n"
                   "  channel.send(ch, [4, 5]);\n"
                   "  let got = task.join(t);\n"
                   "  return got[0] + got[1];\n"
                   "}\n"),
               9, "a parked receiver keeps its incoming value alive");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  let ch = channel.new();\n"
                   "  let a = task.spawn(fn () { return channel.recv(ch); });\n"
                   "  let b = task.spawn(fn () { return channel.recv(ch); });\n"
                   "  let c = task.spawn(fn () { return channel.recv(ch); });\n"
                   "  task.yield();\n"
                   "  task.yield();\n"
                   "  task.yield();\n"
                   "  channel.send(ch, 1);\n"
                   "  channel.send(ch, 2);\n"
                   "  channel.send(ch, 3);\n"
                   "  return task.join(a) + task.join(b) + task.join(c);\n"
                   "}\n"),
               6, "one send wakes exactly one parked receiver");

    require_eq(native_test::eval_int(
                   "fn sender(ch) {\n"
                   "  try { channel.send(ch, 1); return 0; }\n"
                   "  catch (e) { return error.kind(e) == \"channel\"; }\n"
                   "}\n"
                   "fn main() {\n"
                   "  let ch = channel.new();\n"
                   "  let a = task.spawn(sender, [ch]);\n"
                   "  let b = task.spawn(sender, [ch]);\n"
                   "  let c = task.spawn(sender, [ch]);\n"
                   "  task.yield();\n"
                   "  task.yield();\n"
                   "  task.yield();\n"
                   "  channel.close(ch);\n"
                   "  return task.join(a) + task.join(b) + task.join(c);\n"
                   "}\n"),
               3, "close wakes every parked sender");

    require_eq(native_test::eval_int(
                   "fn worker(ch, v) { channel.send(ch, v); }\n"
                   "fn main() {\n"
                   "  let ch = channel.new(4);\n"
                   "  let ids = [];\n"
                   "  let i = 0;\n"
                   "  while (i < 32) {\n"
                   "    push(ids, task.spawn(worker, [ch, i]));\n"
                   "    i += 1;\n"
                   "  }\n"
                   "  let total = 0;\n"
                   "  i = 0;\n"
                   "  while (i < 32) {\n"
                   "    total += channel.recv(ch);\n"
                   "    i += 1;\n"
                   "  }\n"
                   "  for (t in ids) { task.join(t); }\n"
                   "  return total;\n"
                   "}\n"),
               496, "many short lived producers all deliver their value");

    require_eq(native_test::eval_int(
                   "fn main() {\n"
                   "  let ch = channel.new();\n"
                   "  let t = task.spawn(fn () {\n"
                   "    try { channel.recv(ch); return \"woke\"; }\n"
                   "    catch (e) { return error.kind(e); }\n"
                   "  });\n"
                   "  task.yield();\n"
                   "  let asked = task.cancel(t);\n"
                   "  let outcome = task.join(t);\n"
                   "  return (asked == 1) + (outcome == \"cancelled\");\n"
                   "}\n"),
               2, "cancel wakes a receiver parked on a channel");

    native_test::caught_error capacity = native_test::eval_error(
        "fn main() { return channel.new(-1); }");
    require_str(capacity.kind, "range",
                "a negative capacity is a range error");
    require_str(capacity.name, "channel_new",
                "the capacity error names channel_new");

    native_test::caught_error huge = native_test::eval_error(
        "fn main() { return channel.new(1000001); }");
    require_str(huge.kind, "range",
                "an oversized capacity is a range error");

    native_test::caught_error unknown = native_test::eval_error(
        "fn main() { return channel.len(99); }");
    require_str(unknown.kind, "handle",
                "an unknown channel handle is a handle error");
    require_str(unknown.name, "channel",
                "the channel handle error names the module");

    native_test::caught_error send_closed = native_test::eval_error(
        "fn main() {\n"
        "  let ch = channel.new(2);\n"
        "  channel.close(ch);\n"
        "  channel.send(ch, 1);\n"
        "}\n");
    require_str(send_closed.kind, "channel",
                "sending on a closed channel fails");
    require_str(send_closed.name, "channel_send",
                "the send error names channel_send");
}
