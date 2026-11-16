#include "test_harness.h"

#include "common/error.h"
#include "gc/heap/heap.h"
#include "interpreter/vm.h"
#include "lang/lang.h"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

namespace fs = std::filesystem;

// redirects standard error for the duration of one script so the stderr
// natives can be checked without disturbing the test runner output.
struct cerr_capture {
    std::ostringstream stream;
    std::streambuf* saved;

    cerr_capture() {
        saved = std::cerr.rdbuf(stream.rdbuf());
    }

    ~cerr_capture() {
        std::cerr.rdbuf(saved);
    }
};

struct temp_dir {
    fs::path path;

    temp_dir() {
        auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        path = fs::temp_directory_path() /
               ("virex_native_" + std::to_string(stamp));
        fs::create_directories(path);
    }

    ~temp_dir() {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
};

struct run_result {
    std::string out;
    std::int64_t result = 0;
    int exit_code = 0;
    bool exit_requested = false;
};

run_result run_source(const std::string& src,
                      const std::vector<std::string>& args = {}) {
    virex::program p = virex::compile_language(src, "nativetest");
    virex::heap h(1 << 20);
    std::ostringstream out;
    virex::vm_options o;
    o.jit = false;
    o.gc_threshold = 4096;
    o.out = &out;
    o.program_args = args;
    virex::vm m(p, h, o);
    virex::value v = m.run();
    run_result r;
    r.out = out.str();
    if (virex::is_int(v)) {
        r.result = virex::int_of(v);
    }
    r.exit_code = m.exit_code();
    r.exit_requested = m.exit_requested();
    return r;
}

bool run_fails(const std::string& src) {
    try {
        (void)run_source(src);
    } catch (const std::exception&) {
        return true;
    }
    return false;
}

std::string quote(const fs::path& p) {
    return "\"" + p.string() + "\"";
}

}

void test_native_stdlib() {
    temp_dir tmp;
    fs::path a = tmp.path / "a.txt";
    fs::path b = tmp.path / "b.txt";

    std::string write_src =
        "fn main() {\n"
        "  write_file(" + quote(a) + ", \"one\\ntwo\\n\");\n"
        "  append_file(" + quote(a) + ", \"three\\n\");\n"
        "  print(file_exists(" + quote(a) + "));\n"
        "  print(file_exists(" + quote(b) + "));\n"
        "  print(file_size(" + quote(a) + "));\n"
        "  return len(split(trim(read_file(" + quote(a) + ")), \"\\n\"));\n"
        "}";
    run_result r = run_source(write_src);
    require_str(r.out, "1\n0\n14\n", "file io output");
    require_eq(r.result, 3, "file io reads back every line");
    require(fs::exists(a), "write_file created the file");

    std::string list_src =
        "fn main() {\n"
        "  let names = list_dir(" + quote(tmp.path) + ");\n"
        "  sort(names);\n"
        "  return join(names, \"|\") == \"a.txt|b.txt\";\n"
        "}";
    {
        std::ofstream touch(b);
        touch << "x";
    }
    require_eq(run_source(list_src).result, 1, "list_dir is sorted by the caller");

    std::string text_src =
        "fn main() {\n"
        "  let xs = split(\"d,a,c,b\", \",\");\n"
        "  sort(xs);\n"
        "  reverse(xs);\n"
        "  print(join(xs, \"-\"));\n"
        "  print(index_of(xs, \"a\"));\n"
        "  print(index_of(xs, \"zz\"));\n"
        "  return index_of(\"hello\", \"ll\");\n"
        "}";
    r = run_source(text_src);
    require_str(r.out, "d-c-b-a\n3\n-1\n", "split, join, sort, reverse, index_of");
    require_eq(r.result, 2, "index_of works on strings");

    std::string raw_write_src =
        "fn main() {\n"
        "  write(\"a\");\n"
        "  write(1);\n"
        "  write(\"\\n\");\n"
        "  write(2.5);\n"
        "  return 0;\n"
        "}";
    r = run_source(raw_write_src);
    require_str(r.out, "a1\n2.5", "write adds no separators or newline");

    {
        cerr_capture err;
        r = run_source(
            "fn main() {\n"
            "  eprint(\"x\");\n"
            "  eprintln(\"y\");\n"
            "  return 0;\n"
            "}");
        require_str(err.stream.str(), "xy\n", "eprint and eprintln use stderr");
    }

    std::string env_src =
        "fn main() {\n"
        "  let v = env(\"VIREX_TEST_ENV\");\n"
        "  if (v == null) { return 0; }\n"
        "  return v == \"yes\";\n"
        "}";
    setenv("VIREX_TEST_ENV", "yes", 1);
    require_eq(run_source(env_src).result, 1, "env reads the process environment");

    std::string args_src =
        "fn main() {\n"
        "  let a = args();\n"
        "  print(len(a));\n"
        "  return join(a, \" \") == \"one two\";\n"
        "}";
    r = run_source(args_src, {"one", "two"});
    require_str(r.out, "2\n", "args count");
    require_eq(r.result, 1, "args carries the program arguments");

    r = run_source("fn main() { print(\"before\"); exit(9); print(\"after\"); }");
    require_str(r.out, "before\n", "exit stops the program");
    require_eq(r.exit_code, 9, "exit code reaches the vm");
    require(r.exit_requested, "exit marks the vm as stopped");

    require(run_source("fn main() { return time_ms() > 0; }").result == 1,
            "time_ms advances");

    require(run_fails(
        "fn main() { return read_file(\"/definitely/not/here/virex\"); }"),
        "read_file reports a missing file");

    require(run_fails(
        "fn main() { return sleep_ms(-1); }"),
        "sleep_ms rejects negative delays");

    r = run_source("fn main() { remove_file(" + quote(a) + "); return file_exists(" +
                   quote(a) + "); }");
    require_eq(r.result, 0, "remove_file deletes the file");

    r = run_source(
        "fn main() {\n"
        "  print(format(\"{} + {} = {}\", 1, 2, 3));\n"
        "  print(format(\"{1}{0}\", \"a\", \"b\"));\n"
        "  print(format(\"{{x}} {} {}\", \"y\", [1, 2]));\n"
        "  print(format(\"value {} real {}\", true, 2.5));\n"
        "}\n");
    require_str(r.out,
                "1 + 2 = 3\nba\n{x} y [1, 2]\nvalue 1 real 2.5\n",
                "format fills placeholders");

    r = run_source(
        "fn main() {\n"
        "  print(int(sin(0)));\n"
        "  print(int(cos(0)));\n"
        "  print(int(exp(0)));\n"
        "  print(int(log(1)));\n"
        "  print(int(hypot(3, 4)));\n"
        "  print(int(pi()));\n"
        "  return int(atan2(0, 1)) * 100 + int(tan(0));\n"
        "}\n");
    require_str(r.out, "0\n1\n1\n0\n5\n3\n", "math natives return reals");
    require_eq(r.result, 0, "math natives compose with int");

    require(run_fails("fn main() { return format(\"{} {}\", 1); }"),
            "format rejects a missing argument");
    require(run_fails("fn main() { return format(\"{x}\", 1); }"),
            "format rejects a bad placeholder");
    require(run_fails("fn main() { return format(\"}\", 1); }"),
            "format rejects a stray brace");
    require(run_fails("fn main() { return format(\"{9}\", 1); }"),
            "format rejects an out of range index");
    require(run_fails("fn main() { return format(5); }"),
            "format expects a string");
    require(run_fails("fn main() { return sin(\"x\"); }"),
            "math natives expect numbers");
}
