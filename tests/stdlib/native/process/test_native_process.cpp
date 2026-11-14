#include "test_harness.h"

#include "gc/heap/heap.h"
#include "interpreter/vm.h"
#include "lang/lang.h"

#include <sstream>
#include <string>

namespace {

std::int64_t eval_int(const std::string& src) {
    virex::program p = virex::compile_language(src, "proctest");
    virex::heap h(1 << 20);
    virex::vm_options o;
    o.jit = false;
    o.gc_threshold = 4096;
    virex::vm m(p, h, o);
    virex::value v = m.run();
    require(virex::is_int(v), "expected an int result");
    return virex::int_of(v);
}

bool run_fails(const std::string& src) {
    try {
        (void)eval_int(src);
    } catch (const std::exception&) {
        return true;
    }
    return false;
}

} // namespace

void test_native_process() {
    require_eq(eval_int(
                   "fn main() {\n"
                   "  let r = process_run([\"/bin/echo\", \"hello\"], null);\n"
                   "  return r[0] == 0 && r[1] == \"hello\\n\" && len(r[2]) == 0;\n"
                   "}\n"),
               1, "process_run captures stdout and an exit status");

    require_eq(eval_int(
                   "fn main() {\n"
                   "  let r = process_shell(\"exit 3\", null);\n"
                   "  return r[0];\n"
                   "}\n"),
               3, "process_shell reports the child exit code");

    require_eq(eval_int(
                   "fn main() {\n"
                   "  let r = process_shell(\"printf abc\", null);\n"
                   "  return r[0] == 0 && r[1] == \"abc\";\n"
                   "}\n"),
               1, "process_shell runs a command without a trailing newline");

    require_eq(eval_int(
                   "fn main() {\n"
                   "  let r = process_shell(\"cat\", \"stdin text\");\n"
                   "  return r[0] == 0 && r[1] == \"stdin text\";\n"
                   "}\n"),
               1, "process_shell feeds stdin to the child");

    require_eq(eval_int(
                   "fn main() {\n"
                   "  let r = process_shell(\"echo oops >&2\", null);\n"
                   "  return r[0] == 0 && r[2] == \"oops\\n\";\n"
                   "}\n"),
               1, "process_shell captures stderr separately");

    require_eq(eval_int(
                   "fn main() {\n"
                   "  let big = repeat(\"x\", 200000);\n"
                   "  let r = process_shell(\"cat\", big);\n"
                   "  return r[0] == 0 && r[1] == big;\n"
                   "}\n"),
               1, "large stdin and stdout do not deadlock");

    require_eq(eval_int(
                   "fn main() {\n"
                   "  let r = process_run([\"/no/such/virex-program\"], null);\n"
                   "  return r[0];\n"
                   "}\n"),
               127, "a missing program follows the shell 127 convention");

    require(run_fails("fn main() { process_run([], null); }\n"),
            "process_run rejects an empty argv");
    require(run_fails("fn main() { process_run([1], null); }\n"),
            "process_run rejects non string arguments");
    require(run_fails("fn main() { process_shell(\"\", null); }\n"),
            "process_shell rejects an empty command");
}
