#include "test_harness.h"

#include "bytecode/assembler.h"
#include "bytecode/verifier.h"
#include "common/checksum.h"
#include "gc/heap/heap.h"
#include "interpreter/vm.h"
#include "lang/module.h"
#include "module/encoder.h"
#include "module/vxc_format.h"
#include "vm/value_formatter.h"

#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#ifndef VIREX_SOURCE_DIR
#define VIREX_SOURCE_DIR "."
#endif

namespace {

bool has_suffix(const std::string& s, const std::string& suffix) {
    return s.size() >= suffix.size() &&
           s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

virex::program load_program(const std::string& path) {
    if (has_suffix(path, ".vxc") || has_suffix(path, ".vxbc")) {
        virex::vxc_module mod;
        if (!virex::read_vxc(path, mod)) {
            throw std::runtime_error("cannot read module " + path);
        }
        return virex::vxc_to_program(mod);
    }
    if (has_suffix(path, ".vx")) {
        return virex::compile_module_file(path);
    }
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        throw std::runtime_error("cannot read " + path);
    }
    std::ostringstream source;
    source << in.rdbuf();
    return virex::assemble(source.str(), path);
}

std::string digest(virex::program& p) {
    virex::vxc_module mod = virex::program_to_vxc(p);
    std::vector<std::uint8_t> image = virex::encode_vxc(mod);
    return "sha256:" + virex::sha256_hex(image.data(), image.size());
}

std::string read_text(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
}

// interpreter and jit have to agree on what a program prints, or the jit is a
// second language nobody asked for
std::string run_capture(virex::program p, bool jit) {
    std::ostringstream printed;
    virex::heap h(8 << 20);
    virex::vm_options options;
    options.jit = jit;
    options.hot_threshold = 1;
    options.out = &printed;
    virex::vm machine(p, h, options);
    virex::value result = machine.run();
    printed << "result " << virex::format_value(result) << "\n";
    printed << "exit " << machine.exit_code() << "\n";
    return printed.str();
}

} // namespace

void test_golden() {
    namespace fs = std::filesystem;

    const fs::path root = VIREX_SOURCE_DIR;
    std::ifstream list(root / "tests" / "golden.txt");
    require(list.good(), "tests/golden.txt is readable");

    std::size_t checked = 0;
    std::string line;
    std::size_t line_number = 0;
    while (std::getline(list, line)) {
        ++line_number;
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        std::size_t at = 0;
        while (at < line.size() &&
               std::isspace(static_cast<unsigned char>(line[at]))) {
            ++at;
        }
        if (at == line.size() || line[at] == '#') {
            continue;
        }

        const std::size_t split = line.find_first_of(" \t", at);
        require(split != std::string::npos,
                "golden line " + std::to_string(line_number) + " has a path");
        std::string expected = line.substr(at, split - at);
        std::size_t path_at = split;
        while (path_at < line.size() &&
               std::isspace(static_cast<unsigned char>(line[path_at]))) {
            ++path_at;
        }
        require(path_at < line.size(),
                "golden line " + std::to_string(line_number) + " has a path");

        const std::string relative = line.substr(path_at);
        virex::program p = load_program((root / relative).string());
        virex::verify(p, 65536);
        require_str(digest(p), expected, "golden digest: " + relative);
        ++checked;
    }
    require(checked >= 20, "the golden list covers the examples");

    // the directory a file sits in must not reach the image, or the same source
    // would produce different artifacts on two machines
    const fs::path temp = fs::temp_directory_path() / "virex-golden-crossdir";
    fs::remove_all(temp);
    fs::create_directories(temp);
    {
        std::ofstream out(temp / "fib.vx", std::ios::binary);
        out << read_text(root / "examples" / "fib.vx");
    }

    virex::program here =
        virex::compile_module_file((root / "examples" / "fib.vx").string());
    virex::verify(here, 65536);
    virex::program moved = virex::compile_module_file((temp / "fib.vx").string());
    virex::verify(moved, 65536);
    require_str(digest(moved), digest(here),
                "a copied source seals to the same digest");
    fs::remove_all(temp);

    // a linked program knows which module every line came from, and the names
    // are relative to the entry directory rather than the checkout
    virex::program linked = virex::compile_module_file(
        (root / "examples" / "modules" / "main.vx").string());
    virex::verify(linked, 65536);
    bool saw_main = false;
    bool saw_util = false;
    for (const auto& file : linked.files) {
        saw_main = saw_main || file == "main.vx";
        saw_util = saw_util || file == "util.vx";
        require(file.find(root.string()) == std::string::npos,
                "file table never stores the checkout path");
    }
    require(saw_main, "entry module names its file");
    require(saw_util, "imported module names its file");
    for (const auto& entry : linked.lines) {
        require(entry.file < linked.files.size(),
                "every line points at a known file");
    }

    // same input, two execution engines, one answer
    const std::vector<std::string> examples = {
        "fib.vx",
        "loops.vx",
        "records.vx",
    };
    for (const auto& name : examples) {
        virex::program p =
            virex::compile_module_file((root / "examples" / name).string());
        virex::verify(p, 65536);
        require_str(run_capture(p, true), run_capture(p, false),
                    "jit and interpreter agree on " + name);
    }
}
