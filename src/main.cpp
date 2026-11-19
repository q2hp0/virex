#include "bytecode/assembler.h"
#include "bytecode/cfg.h"
#include "bytecode/diff.h"
#include "bytecode/disassembler.h"
#include "bytecode/optimizer.h"
#include "bytecode/stats.h"
#include "bytecode/verifier.h"
#include "common/error.h"
#include "common/checksum.h"
#include "debugger/debugger.h"
#include "debugger/trace_walker.h"
#include "gc/heap/heap.h"
#include "interpreter/vm.h"
#include "jit/jit.h"
#include "lang/lang.h"
#include "lang/module.h"
#include "lsp/server.h"
#include "module/encoder.h"
#include "module/vxc_format.h"
#include "stdlib/builtins.h"
#include "stdlib/native/fs/fs_io.h"

#include <cctype>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

namespace {

void usage() {
    std::cout
        << "virex [options] file.vx|file.vxasm|file.vxc\n"
        << "  lsp              run the language server on stdin and stdout\n"
        << "  --disasm         dump bytecode and exit\n"
        << "  --check          verify only and exit\n"
        << "  --analyze        print cfg, opcode and peephole report and exit\n"
        << "  --opt            run the peephole optimizer before executing\n"
        << "  --emit file      write a .vxc module and exit\n"
        << "  --emit-asm file  write reassemblable assembly and exit\n"
        << "  --hash           print the sha-256 of the canonical module and exit\n"
        << "  --verify file    check paths against a sha-256 list, '-' for stdin\n"
        << "  --diff a b       compare two programs instruction by instruction\n"
        << "  --patch file     replace or add functions in the target, then run it\n"
        << "  -I dir           add a module include directory\n"
        << "  --include dir    add a module include directory\n"
        << "  --no-jit         interpreter only\n"
        << "  --gc-stress      collect on every allocation\n"
        << "  --hot n          block hit threshold (default 32)\n"
        << "  --heap bytes     initial heap size (default 4m)\n"
        << "  --heap-max bytes maximum heap size (default 1g)\n"
        << "  --gc bytes       gc threshold (default 64k)\n"
        << "  --fuel n         run at most n instructions, 0 is unlimited\n"
        << "  --trace          print jit compilation events\n"
        << "  --debug          start the bytecode debugger\n"
        << "  --debug-script f run debugger commands from a file\n"
        << "  --break pc       set a breakpoint (used with --debug)\n"
        << "  --stats          print run stats\n"
        << "  --version        print version and exit\n";
}

bool ends_with(const std::string& s, const std::string& suffix) {
    return s.size() >= suffix.size() &&
           s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

bool read_file(const std::string& path, std::string& out) {
    std::error_code ec;
    constexpr std::size_t max_source_read = 64 * 1024 * 1024;
    return virex::fsx::read_file(path, out, max_source_read, ec);
}

bool write_text(const std::string& path, const std::string& text) {
    std::ofstream out(path, std::ios::binary);
    if (!out) {
        return false;
    }
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
    return out.good();
}

std::size_t number(const std::string& s) {
    if (s.empty() || s[0] == '-') {
        throw std::runtime_error("bad number: " + s);
    }
    std::size_t used = 0;
    unsigned long long v = 0;
    try {
        v = std::stoull(s, &used, 0);
    } catch (const std::exception&) {
        throw std::runtime_error("bad number: " + s);
    }
    if (used != s.size()) {
        throw std::runtime_error("bad number: " + s);
    }
    return static_cast<std::size_t>(v);
}

// one entry point for every input form, so --diff and the normal run agree on
// what a program is
virex::program load_program(const std::string& path,
                            const virex::module_options& options) {
    if (ends_with(path, ".vxc") || ends_with(path, ".vxbc")) {
        virex::vxc_module mod;
        if (!virex::read_vxc(path, mod)) {
            throw std::runtime_error("cannot read module " + path);
        }
        virex::program p = virex::vxc_to_program(mod);
        if (p.functions.empty()) {
            throw std::runtime_error(path + ": module has no function table");
        }
        return p;
    }
    if (ends_with(path, ".vx")) {
        return virex::compile_module_file(path, options);
    }
    std::string source;
    if (!read_file(path, source)) {
        throw std::runtime_error("cannot read " + path);
    }
    return virex::assemble(source, path);
}

// load, check, and optionally optimize. --hash and --verify both go through
// this, otherwise they would slowly drift apart and disagree at the worst time
virex::program prepared_program(const std::string& path,
                                const virex::module_options& module_options,
                                const virex::vm_options& options,
                                bool optimize) {
    virex::program p = load_program(path, module_options);
    virex::verify(p, options.stack_limit);
    if (optimize) {
        virex::optimize_program(p);
        virex::verify(p, options.stack_limit);
    }
    return p;
}

// the digest names the bytes --emit would write. it is not a digest of the
// input file, which is why a .vx and its emitted .vxc agree
std::string canonical_digest(virex::program& p) {
    virex::vxc_module mod = virex::program_to_vxc(p);
    std::vector<std::uint8_t> image = virex::encode_vxc(mod);
    return "sha256:" + virex::sha256_hex(image.data(), image.size());
}

bool verify_hash_list(const std::string& list_path,
                      const virex::module_options& module_options,
                      const virex::vm_options& options, bool optimize) {
    std::ifstream file;
    std::istream* input = &std::cin;
    if (list_path != "-") {
        file.open(list_path);
        if (!file) {
            throw std::runtime_error("cannot read " + list_path);
        }
        input = &file;
    }

    std::string line;
    std::size_t checked = 0;
    std::size_t failed = 0;
    while (std::getline(*input, line)) {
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

        std::size_t split = line.find_first_of(" \t", at);
        std::size_t path_at = split;
        std::string expected = line.substr(at, split == std::string::npos
                                                   ? std::string::npos
                                                   : split - at);
        while (path_at != std::string::npos && path_at < line.size() &&
               std::isspace(static_cast<unsigned char>(line[path_at]))) {
            ++path_at;
        }
        if (split == std::string::npos || path_at >= line.size()) {
            std::cerr << "bad hash line: " << line << "\n";
            ++failed;
            continue;
        }

        std::string ref = line.substr(path_at);
        ++checked;
        try {
            virex::program p =
                prepared_program(ref, module_options, options, optimize);
            std::string got = canonical_digest(p);
            if (got != expected) {
                std::cerr << "mismatch: " << ref << "\n"
                          << "  expected " << expected << "\n"
                          << "  got      " << got << "\n";
                ++failed;
            }
        } catch (const std::exception& e) {
            std::cerr << "cannot check " << ref << ": " << e.what() << "\n";
            ++failed;
        }
    }

    if (failed == 0) {
        std::cout << "ok: " << checked << " file";
        if (checked != 1) {
            std::cout << "s";
        }
        std::cout << "\n";
    }
    return failed == 0;
}

// a runtime error is only half useful without the stack that produced it. the
// machine is still alive here, so the frames are the ones that actually failed
void report_vm_error(virex::vm& machine, const virex::vm_error& e) {
    std::cerr << "vm error at " << e.pc << ": " << e.what() << "\n";
    virex::trace_walker walker(machine);
    std::cerr << walker.render(
        walker.walk(static_cast<std::uint32_t>(e.pc)));
}

} // namespace

int main(int argc, char** argv) {
    if (argc > 1 && std::string(argv[1]) == "lsp") {
        virex::lsp::server server;
        return server.run(std::cin, std::cout);
    }

    bool dump = false;
    bool stats = false;
    bool check_only = false;
    bool analyze = false;
    bool optimize = false;
    bool hash_only = false;
    bool debug = false;
    std::string debug_script;
    std::vector<std::uint32_t> breakpoints;
    virex::vm_options options;
    virex::module_options module_options;
    std::size_t heap_size = 4 * 1024 * 1024;
    std::size_t heap_max = 1024ULL * 1024 * 1024;
    std::string path;
    std::string emit_path;
    std::string emit_asm_path;
    std::string diff_left;
    std::string diff_right;
    std::string patch_path;
    std::string verify_path;
    std::vector<std::string> program_args;
    bool passthrough = false;

    try {
        for (int i = 1; i < argc; ++i) {
            std::string a = argv[i];
            if (passthrough) {
                program_args.push_back(a);
                continue;
            }
            if (a == "--") {
                passthrough = true;
            } else if (a == "--help" || a == "-h") {
                usage();
                return 0;
            } else if (a == "--version") {
                std::cout << "virex 0.9\n";
                return 0;
            } else if (a == "--disasm") {
                dump = true;
            } else if (a == "--check") {
                check_only = true;
            } else if (a == "--analyze") {
                analyze = true;
            } else if (a == "--opt") {
                optimize = true;
            } else if (a == "--hash") {
                hash_only = true;
            } else if (a == "--debug") {
                debug = true;
            } else if (a == "--debug-script") {
                if (++i >= argc) throw std::runtime_error("--debug-script needs a path");
                debug_script = argv[i];
            } else if (a == "--break") {
                if (++i >= argc) throw std::runtime_error("--break needs a bytecode offset");
                breakpoints.push_back(static_cast<std::uint32_t>(number(argv[i])));
            } else if (a == "--no-jit") {
                options.jit = false;
            } else if (a == "--trace") {
                options.trace = true;
            } else if (a == "--stats") {
                stats = true;
            } else if (a == "--gc-stress") {
                options.gc_stress = true;
            } else if (a == "--hot") {
                if (++i >= argc) throw std::runtime_error("--hot needs a value");
                options.hot_threshold = number(argv[i]);
            } else if (a == "--heap") {
                if (++i >= argc) throw std::runtime_error("--heap needs a value");
                heap_size = number(argv[i]);
            } else if (a == "--heap-max") {
                if (++i >= argc) throw std::runtime_error("--heap-max needs a value");
                heap_max = number(argv[i]);
            } else if (a == "--gc") {
                if (++i >= argc) throw std::runtime_error("--gc needs a value");
                options.gc_threshold = number(argv[i]);
            } else if (a == "--fuel") {
                if (++i >= argc) throw std::runtime_error("--fuel needs a value");
                options.fuel = number(argv[i]);
            } else if (a == "--emit") {
                if (++i >= argc) throw std::runtime_error("--emit needs a path");
                emit_path = argv[i];
            } else if (a == "--emit-asm") {
                if (++i >= argc) throw std::runtime_error("--emit-asm needs a path");
                emit_asm_path = argv[i];
            } else if (a == "--diff") {
                if (i + 2 >= argc) {
                    throw std::runtime_error("--diff needs two paths");
                }
                diff_left = argv[++i];
                diff_right = argv[++i];
            } else if (a == "--patch") {
                if (++i >= argc) throw std::runtime_error("--patch needs a path");
                patch_path = argv[i];
            } else if (a == "--verify") {
                if (++i >= argc) throw std::runtime_error("--verify needs a path");
                verify_path = argv[i];
            } else if (a == "-I" || a == "--include") {
                if (++i >= argc) throw std::runtime_error(a + " needs a directory");
                module_options.include_dirs.push_back(argv[i]);
            } else if (a.rfind("-I", 0) == 0 && a.size() > 2) {
                module_options.include_dirs.push_back(a.substr(2));
            } else if (!a.empty() && a[0] == '-') {
                throw std::runtime_error("unknown option: " + a);
            } else if (path.empty()) {
                path = a;
            } else {
                program_args.push_back(a);
            }
        }

        options.program_args = program_args;

        if (!verify_path.empty()) {
            if (!path.empty()) {
                throw std::runtime_error("--verify does not take a program path");
            }
            if (!diff_left.empty()) {
                throw std::runtime_error("--verify cannot be combined with --diff");
            }
            if (!patch_path.empty()) {
                throw std::runtime_error("--verify cannot be combined with --patch");
            }
            return verify_hash_list(verify_path, module_options, options,
                                    optimize)
                       ? 0
                       : 1;
        }

        if (!diff_left.empty() && !patch_path.empty()) {
            throw std::runtime_error("--patch cannot be combined with --diff");
        }

        if (!diff_left.empty()) {
            virex::program before = load_program(diff_left, module_options);
            virex::program after = load_program(diff_right, module_options);
            if (optimize) {
                virex::optimize_program(before);
                virex::optimize_program(after);
            }
            virex::verify(before, options.stack_limit);
            virex::verify(after, options.stack_limit);
            virex::diff_result d = virex::diff_programs(
                before, after, diff_left, diff_right);
            std::cout << d.text;
            return d.identical ? 0 : 1;
        }

        if (path.empty()) {
            usage();
            return 1;
        }

        virex::program p = load_program(path, module_options);

        if (!patch_path.empty()) {
            // the patch lives after the target's last byte, so the target has
            // to be sound before we trust its size
            virex::verify(p, options.stack_limit);
            std::string patch_source;
            if (!read_file(patch_path, patch_source)) {
                throw std::runtime_error("cannot read " + patch_path);
            }
            virex::program before_patch = p;
            p = virex::assemble_patch(patch_source, p, patch_path);

            // adding "main" to a target that calls "m0__main" is almost always
            // a typo, and a silent dead function is a bad way to learn that
            for (std::size_t i = before_patch.functions.size();
                 i < p.functions.size(); ++i) {
                const std::string& added = p.functions[i].name;
                for (const auto& f : before_patch.functions) {
                    if (f.name != added &&
                        virex::display_symbol_name(f.name) ==
                            virex::display_symbol_name(added)) {
                        std::cerr << patch_path << ": added " << added
                                  << " but the target calls it " << f.name
                                  << "\n";
                        break;
                    }
                }
            }
        }

        virex::verify(p, options.stack_limit);

        if (optimize) {
            virex::optimize_program(p);
            virex::verify(p, options.stack_limit);
        }

        // the digest covers exactly the bytes --emit would write, so two
        // builds that agree here produce interchangeable artifacts
        if (hash_only) {
            std::cout << canonical_digest(p) << "  " << path << "\n";
            return 0;
        }

        if (analyze) {
            virex::control_flow_graph cfg = virex::build_cfg(p);
            std::size_t reachable = 0;
            std::size_t unreachable_bytes = 0;
            for (const auto& b : cfg.blocks) {
                if (b.reachable) {
                    ++reachable;
                } else {
                    unreachable_bytes += b.end - b.start;
                }
            }
            std::cout << "analysis: " << path << "\n";
            std::cout << "functions: " << p.functions.size() << "\n";
            std::cout << "globals: " << p.global_count << "\n";
            std::cout << "code bytes: " << p.code.size() << "\n";
            std::cout << "blocks: " << cfg.blocks.size() << " (reachable "
                      << reachable << ", unreachable "
                      << (cfg.blocks.size() - reachable) << ")\n";
            std::cout << "dead bytes: " << unreachable_bytes << "\n";

            std::vector<virex::opt_hint> hints = virex::find_peephole_hints(
                p.code.data(), p.code.size());
            std::cout << "peephole hints: " << hints.size() << "\n";
            for (const auto& hint : hints) {
                std::cout << "  at " << hint.offset << " (" << hint.size
                          << " bytes): " << hint.reason << "\n";
            }

            std::cout << "opcode histogram:\n";
            std::cout << virex::render_histogram(
                virex::opcode_histogram(p.code.data(), p.code.size()));
            return 0;
        }

        if (dump) {
            std::cout << virex::disassemble(p);
            return 0;
        }
        if (!emit_asm_path.empty()) {
            if (!write_text(emit_asm_path, virex::disassemble(
                                               p, virex::disasm_style::assembly))) {
                std::cerr << "cannot write " << emit_asm_path << "\n";
                return 1;
            }
            return 0;
        }
        if (!emit_path.empty()) {
            virex::vxc_module mod = virex::program_to_vxc(p);
            if (!virex::write_vxc(emit_path, mod)) {
                std::cerr << "cannot write " << emit_path << "\n";
                return 1;
            }
            return 0;
        }
        if (check_only) {
            std::cout << "ok: " << path << "\n";
            return 0;
        }

        if (debug || !debug_script.empty()) {
            options.jit = false;
            virex::heap h(heap_size, heap_max);
            virex::vm machine(p, h, options);
            std::ifstream script;
            std::istream* input = &std::cin;
            if (!debug_script.empty()) {
                script.open(debug_script);
                if (!script) {
                    std::cerr << "cannot read debug script " << debug_script << "\n";
                    return 1;
                }
                input = &script;
            }
            virex::debugger dbg(machine, *input, std::cout,
                                debug && debug_script.empty());
            for (std::uint32_t pc : breakpoints) {
                dbg.add_breakpoint(pc);
            }
            try {
                return dbg.run();
            } catch (const virex::vm_error& e) {
                report_vm_error(machine, e);
                return 1;
            }
        }

        virex::heap h(heap_size, heap_max);
        virex::vm machine(p, h, options);
        try {
            virex::value result = machine.run();

            if (stats) {
                const auto& s = machine.stats();
                std::cout << "result: " << virex::format_value(result, h, 0) << "\n";
                std::cout << "ops: " << s.interpreted_ops << "\n";
                if (options.fuel != 0) {
                    std::cout << "fuel used: " << s.interpreted_ops << " / "
                              << options.fuel << "\n";
                }
                std::cout << "jit blocks run: " << s.jit_blocks << "\n";
                std::cout << "jit compiles: " << machine.jit()->compiled_count() << "\n";
                std::cout << "gc runs: " << s.gc_collections << "\n";
                std::cout << "live objects: " << h.live_objects() << "\n";
                std::cout << "heap bytes: " << h.live_bytes() << " / " << h.capacity() << "\n";
            }
            return machine.exit_code();
        } catch (const virex::vm_error& e) {
            report_vm_error(machine, e);
            return 1;
        }
    } catch (const virex::lang_error& e) {
        std::cerr << path << ":" << e.line << ":" << e.column << ": " << e.what() << "\n";
        return 1;
    } catch (const virex::asm_error& e) {
        std::cerr << path << ":" << e.line << ": " << e.what() << "\n";
        return 1;
    } catch (const virex::verify_error& e) {
        std::cerr << "verify error at " << e.pc << ": " << e.what() << "\n";
        return 1;
    } catch (const virex::vm_error& e) {
        std::cerr << "vm error at " << e.pc << ": " << e.what() << "\n";
        return 1;
    } catch (const std::exception& e) {
        std::cerr << "virex: " << e.what() << "\n";
        return 1;
    }
}
