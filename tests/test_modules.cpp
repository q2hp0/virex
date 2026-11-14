#include "test_harness.h"

#include "bytecode/assembler.h"
#include "bytecode/disassembler.h"
#include "bytecode/verifier.h"
#include "common/error.h"
#include "gc/heap/heap.h"
#include "interpreter/vm.h"
#include "lang/module.h"
#include "module/encoder.h"

#include <filesystem>
#include <fstream>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

#include <unistd.h>

namespace {

namespace fs = std::filesystem;

std::int64_t run_program(virex::program& p, bool use_jit = false) {
    virex::heap h(2 << 20);
    virex::vm_options o;
    o.jit = use_jit;
    o.hot_threshold = 2;
    o.gc_threshold = 1024;
    virex::vm m(p, h, o);
    return virex::int_of(m.run());
}

std::string run_output(virex::program& p, bool use_jit = false) {
    virex::heap h(2 << 20);
    std::ostringstream out;
    virex::vm_options o;
    o.jit = use_jit;
    o.hot_threshold = 2;
    o.gc_threshold = 1024;
    o.out = &out;
    virex::vm m(p, h, o);
    m.run();
    return out.str();
}

struct temp_dir {
    fs::path path;

    temp_dir() {
        static int counter = 0;
        path = fs::temp_directory_path() /
               ("virex_modules_" + std::to_string(::getpid()) + "_" +
                std::to_string(counter++));
        std::error_code ec;
        fs::remove_all(path, ec);
        fs::create_directories(path, ec);
    }

    ~temp_dir() {
        std::error_code ec;
        fs::remove_all(path, ec);
    }

    fs::path write(const std::string& name, const std::string& text) {
        fs::path file = path / name;
        std::ofstream out(file, std::ios::binary);
        out << text;
        return file;
    }
};

// linker errors carry text, but these tests only care that the right failure happened
std::string failure_message(const std::function<void()>& fn) {
    try {
        fn();
    } catch (const std::exception& e) {
        return e.what();
    }
    return std::string();
}

void require_contains(const std::string& text, const std::string& needle,
                      const std::string& what) {
    require(text.find(needle) != std::string::npos,
            what + ": \"" + text + "\" does not contain \"" + needle + "\"");
}

} // namespace

void test_modules() {
    using namespace virex;

    // in memory compile, scan, and link without touching the filesystem
    module_decls decls = scan_module(
        "import \"dep.vx\";\n"
        "var hidden = 1;\n"
        "fn add(a, b) { return a + b; }\n");
    require_eq(static_cast<std::int64_t>(decls.imports.size()), 1,
               "scan imports");
    require_str(decls.imports[0], "dep.vx", "scan import path");
    require_eq(static_cast<std::int64_t>(decls.functions.size()), 1,
               "scan functions");
    require_str(decls.functions[0], "add", "scan function name");
    require_eq(static_cast<std::int64_t>(decls.globals.size()), 1,
               "scan globals");

    module_compile_context dep_context;
    dep_context.module_name = "dep";
    dep_context.prefix = "m1";
    dep_context.source_name = "dep.vx";
    module_unit dep = compile_module(
        "fn add(a, b) { return a + b; }\n", dep_context);

    module_compile_context app_context;
    app_context.module_name = "app";
    app_context.prefix = "m0";
    app_context.source_name = "app.vx";
    app_context.require_main = true;
    app_context.visible_functions = {{"add", "m1__add"}};
    module_unit app = compile_module(
        "fn main() { return add(2, 3); }\n", app_context);

    program linked = link_module_units({dep, app}, 1, "linked");
    require_str(linked.functions.front().name, "__vx_entry", "entry wrapper");
    require_eq(run_program(linked), 5, "linked module call");
    require_eq(run_program(linked, true), 5, "linked module call under jit");

    temp_dir dir;

    // two files, one import, private module state shared across calls
    dir.write("lib.vx",
              "var counter = 10;\n"
              "fn bump(x) {\n"
              "    counter = counter + x;\n"
              "    return counter;\n"
              "}\n"
              "fn peek() {\n"
              "    return counter;\n"
              "}\n");
    fs::path app_path = dir.write(
        "app.vx",
        "import \"lib.vx\";\n"
        "fn main() {\n"
        "    print(bump(5));\n"
        "    print(bump(2));\n"
        "    print(peek());\n"
        "}\n");
    program p = compile_module_file(app_path.string());
    require_str(run_output(p), "15\n17\n17\n", "module state output");
    require_str(run_output(p, true), "15\n17\n17\n", "module state under jit");
    require(p.global_count >= 1, "module globals linked");

    // every function carries a source line, including imported ones
    require(!p.lines.empty(), "modules keep line table");
    bool saw_import_main = false;
    bool saw_import_bump = false;
    for (const auto& f : p.functions) {
        if (f.name == "m0__main") {
            saw_import_main = true;
        }
        if (f.name == "m1__bump") {
            saw_import_bump = true;
        }
        if (f.name != "__vx_entry") {
            require(p.line_at(f.entry) != nullptr,
                    "line info for " + f.name);
        }
    }
    require(saw_import_main, "entry module is mangled");
    require(saw_import_bump, "imported function is mangled");

    // the linked program survives the .vxc container unchanged
    virex::vxc_module packed = virex::program_to_vxc(p);
    virex::program unpacked = virex::vxc_to_program(packed);
    require_str(run_output(unpacked), "15\n17\n17\n", "modules through vxc");

    // the same linked program after a trip through emitted assembly
    virex::program rebuilt = virex::assemble(
        virex::disassemble(p, virex::disasm_style::assembly),
        "modules-dump");
    virex::verify(rebuilt, 1 << 16);
    require_str(run_output(rebuilt), "15\n17\n17\n",
                "modules through emitted assembly");

    // globals of an imported module are not visible to the importer
    fs::path leak = dir.write(
        "leak.vx",
        "import \"lib.vx\";\n"
        "fn main() {\n"
        "    print(counter);\n"
        "}\n");
    std::string leak_msg = failure_message(
        [&] { compile_module_file(leak.string()); });
    require_contains(leak_msg, "unknown variable: counter", "private globals");

    // a missing import fails at resolve time
    fs::path missing = dir.write(
        "missing.vx",
        "import \"nope.vx\";\n"
        "fn main() { return 0; }\n");
    std::string missing_msg = failure_message(
        [&] { compile_module_file(missing.string()); });
    require_contains(missing_msg, "cannot resolve import", "missing import");

    // cycles are rejected before compiling
    dir.write("cycle_a.vx",
              "import \"cycle_b.vx\";\n"
              "fn main() { return 0; }\n");
    dir.write("cycle_b.vx",
              "import \"cycle_a.vx\";\n"
              "fn bee() { return 1; }\n");
    std::string cycle_msg = failure_message(
        [&] { compile_module_file((dir.path / "cycle_a.vx").string()); });
    require_contains(cycle_msg, "import cycle", "import cycle");

    // imports are direct: a dependency of a dependency is not visible
    dir.write("deep.vx", "fn deep_value() { return 9; }\n");
    dir.write("middle.vx",
              "import \"deep.vx\";\n"
              "fn middle_value() { return deep_value(); }\n");
    fs::path transitive = dir.write(
        "transitive.vx",
        "import \"middle.vx\";\n"
        "fn main() { return deep_value(); }\n");
    std::string transitive_msg = failure_message(
        [&] { compile_module_file(transitive.string()); });
    require_contains(transitive_msg, "unknown function: deep_value",
                     "transitive import visibility");

    // a diamond includes the shared module once and keeps its state
    dir.write("shared.vx",
              "var start = 1;\n"
              "fn tick() {\n"
              "    start = start + 1;\n"
              "    return start;\n"
              "}\n");
    dir.write("left.vx",
              "import \"shared.vx\";\n"
              "fn left_tick() { return tick(); }\n");
    dir.write("right.vx",
              "import \"shared.vx\";\n"
              "fn right_tick() { return tick(); }\n");
    fs::path diamond = dir.write(
        "diamond.vx",
        "import \"left.vx\";\n"
        "import \"right.vx\";\n"
        "import \"shared.vx\";\n"
        "fn main() {\n"
        "    print(left_tick());\n"
        "    print(right_tick());\n"
        "    print(tick());\n"
        "}\n");
    program diamond_program = compile_module_file(diamond.string());
    require_str(run_output(diamond_program), "2\n3\n4\n", "diamond module");

    // include dirs and extensionless imports
    std::error_code ec;
    fs::create_directories(dir.path / "libdir", ec);
    dir.write("libdir/util.vx",
              "fn triple(x) { return x * 3; }\n");
    fs::path include_app = dir.write(
        "include_app.vx",
        "import \"util\";\n"
        "fn main() { return triple(4); }\n");
    module_options options;
    options.include_dirs.push_back((dir.path / "libdir").string());
    program include_program =
        compile_module_file(include_app.string(), options);
    require_eq(run_program(include_program), 12, "include dir import");

    // global initialisers run dependency first, so a module may call into an
    // imported module while setting up its own globals
    dir.write("seed.vx",
              "var seed = 4;\n"
              "fn base() { return seed; }\n");
    fs::path global_app = dir.write(
        "global_app.vx",
        "import \"seed.vx\";\n"
        "var value = base() + 1;\n"
        "fn main() { return value; }\n");
    program global_program = compile_module_file(global_app.string());
    require_eq(run_program(global_program), 5, "dependency init order");

    // the emitted program keeps the entry path as its name
    require_str(p.name, app_path.string(), "program name");
}
