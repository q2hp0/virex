#include "test_harness.h"

#include "gc/heap/heap.h"
#include "interpreter/vm.h"
#include "lang/lang.h"

#include <sstream>
#include <string>

namespace {

std::string eval_output(const std::string& src) {
    virex::program p = virex::compile_language(src, "enctest");
    virex::heap h(1 << 20);
    std::ostringstream out;
    virex::vm_options o;
    o.jit = false;
    o.gc_threshold = 4096;
    o.out = &out;
    virex::vm m(p, h, o);
    m.run();
    return out.str();
}

std::int64_t eval_int(const std::string& src) {
    virex::program p = virex::compile_language(src, "enctest");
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

void test_native_encoding() {
    require_str(eval_output(
        "fn main() {\n"
        "  print(base64_encode(\"hello\"));\n"
        "  print(base64_decode(\"aGVsbG8=\"));\n"
        "  print(base64_encode(\"\"));\n"
        "  print(hex_encode(\"hi\"));\n"
        "  print(hex_decode(\"6869\"));\n"
        "  print(url_encode(\"a b&c/\"));\n"
        "  print(url_decode(\"a+b%26c%2F\"));\n"
        "}\n"),
        "aGVsbG8=\nhello\n\n6869\nhi\na%20b%26c%2F\na b&c/\n",
        "base64, hex, and url round trips");

    require_eq(eval_int(
                   "fn main() {\n"
                   "  let raw = \"\\x00\\x01\\xff\";\n"
                   "  return hex_encode(raw) == \"0001ff\" &&\n"
                   "         hex_decode(\"0001ff\") == raw;\n"
                   "}\n"),
               1, "hex handles bytes that are not printable text");

    require_eq(eval_int(
                   "fn main() {\n"
                   "  return base64_decode(\"aGVsbG8\") == \"hello\" &&\n"
                   "         base64_encode(base64_decode(\"AAEC\")) == \"AAEC\";\n"
                   "}\n"),
               1, "base64 accepts missing padding and keeps zero bytes");

    require_eq(eval_int(
                   "fn main() {\n"
                   "  let text = \"line one\\nline two\\n\";\n"
                   "  return base64_decode(base64_encode(text)) == text;\n"
                   "}\n"),
               1, "base64 round trips newlines");

    require(run_fails("fn main() { base64_decode(\"!\"); }\n"),
            "base64 rejects a bad alphabet");
    require(run_fails("fn main() { base64_decode(\"A\"); }\n"),
            "base64 rejects a truncated tail");
    require(run_fails("fn main() { base64_decode(\"AA=A\"); }\n"),
            "base64 rejects misplaced padding");
    require(run_fails("fn main() { hex_decode(\"abc\"); }\n"),
            "hex rejects an odd digit count");
    require(run_fails("fn main() { hex_decode(\"zz\"); }\n"),
            "hex rejects a non hex digit");
    require(run_fails("fn main() { url_decode(\"%2\"); }\n"),
            "url rejects a truncated escape");
    require(run_fails("fn main() { url_decode(\"%zz\"); }\n"),
            "url rejects a non hex escape");
}
