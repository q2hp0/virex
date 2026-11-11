#include "test_harness.h"

#include "gc/heap/heap.h"
#include "interpreter/vm.h"
#include "lang/lang.h"

#include <chrono>
#include <filesystem>
#include <sstream>
#include <string>

namespace {

namespace fs = std::filesystem;

struct temp_dir {
    fs::path path;

    temp_dir() {
        auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        path = fs::temp_directory_path() /
               ("virex_path_" + std::to_string(stamp));
        fs::create_directories(path);
    }

    ~temp_dir() {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
};

// rip
std::string quote(const std::string& text) {
    std::string out = "\"";
    for (char c : text) {
        if (c == '\\' || c == '"') {
            out += '\\';
        }
        out += c;
    }
    out += '"';
    return out;
}

std::string eval_output(const std::string& src) {
    virex::program p = virex::compile_language(src, "pathtest");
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
    virex::program p = virex::compile_language(src, "pathtest");
    virex::heap h(1 << 20);
    virex::vm_options o;
    o.jit = false;
    o.gc_threshold = 4096;
    virex::vm m(p, h, o);
    virex::value v = m.run();
    require(virex::is_int(v), "expected an int result");
    return virex::int_of(v);
}

// i owe u an explanation
bool run_fails(const std::string& src) {
    try {
        (void)eval_int(src);
    } catch (const std::exception&) {
        return true;
    }
    return false;
}

} // namespace

// somehow this works
void test_native_path() {
    require_str(eval_output(
        "fn main() {\n"
        "  print(path_join(\"a\", \"b\", \"c.txt\"));\n"
        "  print(path_join(\"a/\", \"b\"));\n"
        "  print(basename(\"/x/y/z.txt\"));\n"
        "  print(dirname(\"/x/y/z.txt\"));\n"
        "  print(dirname(\"z.txt\"));\n"
        "  print(extension(\"z.tar.gz\"));\n"
        "  print(stem(\"z.tar.gz\"));\n"
        "  print(normalize_path(\"a/./b/../c\"));\n"
        "}\n"),
        "a/b/c.txt\na/b\nz.txt\n/x/y\n.\n.gz\nz.tar\na/c\n",
        "path helpers split and join names");

    require_eq(eval_int("fn main() { return len(cwd()) > 0; }\n"), 1,
               "cwd returns the working directory");

    temp_dir temp;
    const std::string sub = (temp.path / "deep" / "nested").string();
    const std::string old_file = (temp.path / "deep" / "nested" / "a.txt").string();
    const std::string new_file = (temp.path / "deep" / "nested" / "b.txt").string();
    const std::string src =
        "fn main() {\n"
        "  print(mkdir(" + quote(sub) + "));\n"
        "  print(dir_exists(" + quote(sub) + "));\n"
        "  write_file(" + quote(old_file) + ", \"hi\");\n"
        "  print(file_exists(" + quote(old_file) + "));\n"
        "  print(file_size(" + quote(old_file) + "));\n"
        "  print(rename_file(" + quote(old_file) + ", " + quote(new_file) + "));\n"
        "  print(file_exists(" + quote(old_file) + "));\n"
        "  print(file_exists(" + quote(new_file) + "));\n"
        "  print(remove_file(" + quote(new_file) + "));\n"
        "  print(remove_dir(" + quote(sub) + "));\n"
        "  print(dir_exists(" + quote(sub) + "));\n"
        "}\n";
    require_str(eval_output(src),
                "1\n1\n1\n2\n1\n0\n1\n1\n1\n0\n",
                "mkdir, rename, and remove_dir touch the filesystem");

    require(run_fails("fn main() { return basename(1); }\n"),
            "basename expects a string");
    require(run_fails("fn main() { return path_join(\"a\", 2); }\n"),
            "path_join expects strings");
    require(run_fails("fn main() { return rename_file(\"a\", 2); }\n"),
            "rename_file expects strings");
    require(run_fails("fn main() { return len(path_join()); }\n"),
            "path_join needs at least one part");
}
// yolo
// cant explain rn
