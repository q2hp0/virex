#include "bytecode/assembler.h"
#include "bytecode/cfg.h"
#include "bytecode/disassembler.h"
#include "bytecode/optimizer.h"
#include "bytecode/stats.h"
#include "bytecode/verifier.h"
#include "common/error.h"
#include "debugger/debugger.h"
#include "gc/heap/heap.h"
#include "interpreter/vm.h"
#include "jit/jit.h"
#include "lang/lang.h"
#include "lang/module.h"
#include "module/encoder.h"
#include "module/vxc_format.h"
#include "stdlib/builtins.h"

#include <cstdint>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

void usage() {
    std::cout
        << "virex [options] file.vx|file.vxasm|file.vxc\n"
        << "  --disasm         dump bytecode and exit\n"
        << "  --check          verify only and exit\n"
        << "  --analyze        print cfg, opcode and peephole report and exit\n"
        << "  --opt            run the peephole optimizer before executing\n"
        << "  --emit file      write a .vxc module and exit\n"
        << "  --emit-asm file  write disassembly and exit\n"
        << "  -I dir           add a module include directory\n"
        << "  --include dir    add a module include directory\n"
        << "  --no-jit         interpreter only\n"
        << "  --gc-stress      collect on every allocation\n"
        << "  --hot n          block hit threshold (default 32)\n"
        << "  --heap bytes     initial heap size (default 4m)\n"
        << "  --heap-max bytes maximum heap size (default 1g)\n"
        << "  --gc bytes       gc threshold (default 64k)\n"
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
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        return false;
    }
    std::ostringstream s;
    s << f.rdbuf();
    out = s.str();
    return true;
}

// no idea tbh
bool write_text(const std::string& path, const std::string& text) {
    std::ofstream out(path, std::ios::binary);
    if (!out) {
        return false;
    }
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
    return out.good();
}

// ask someone else
std::size_t number(const std::string& s) {
    std::size_t used = 0;
    unsigned long long v = std::stoull(s, &used, 0);
    if (used != s.size()) {
        throw std::runtime_error("bad number: " + s);
    }
    return static_cast<std::size_t>(v);
}

} // namespace

int main(int argc, char** argv) {
    bool dump = false;
    bool stats = false;
    bool check_only = false;
    bool analyze = false;
    bool optimize = false;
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
                std::cout << "virex 0.4\n";
                return 0;
            } else if (a == "--disasm") {
                dump = true;
            } else if (a == "--check") {
                check_only = true;
            } else if (a == "--analyze") {
                analyze = true;
            } else if (a == "--opt") {
                optimize = true;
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
            } else if (a == "--emit") {
                if (++i >= argc) throw std::runtime_error("--emit needs a path");
                emit_path = argv[i];
            } else if (a == "--emit-asm") {
                if (++i >= argc) throw std::runtime_error("--emit-asm needs a path");
                emit_asm_path = argv[i];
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

        if (path.empty()) {
            usage();
            return 1;
        }

        virex::program p;
        if (ends_with(path, ".vxc") || ends_with(path, ".vxbc")) {
            virex::vxc_module mod;
            if (!virex::read_vxc(path, mod)) {
                std::cerr << "cannot read module " << path << "\n";
                return 1;
            }
            p = virex::vxc_to_program(mod);
            if (p.functions.empty()) {
                std::cerr << path << ": module has no function table\n";
                return 1;
            }
        } else if (ends_with(path, ".vx")) {
            p = virex::compile_module_file(path, module_options);
        } else {
            std::string source;
            if (!read_file(path, source)) {
                std::cerr << "cannot read " << path << "\n";
                return 1;
            }
            p = virex::assemble(source, path);
        }

        virex::verify(p, options.stack_limit);

        if (optimize) {
            virex::optimize_program(p);
            virex::verify(p, options.stack_limit);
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
            if (!write_text(emit_asm_path, virex::disassemble(p))) {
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
            return dbg.run();
        }

        virex::heap h(heap_size, heap_max);
        virex::vm machine(p, h, options);
        virex::value result = machine.run();

        if (stats) {
            const auto& s = machine.stats();
            std::cout << "result: " << virex::format_value(result, h, 0) << "\n";
            std::cout << "ops: " << s.interpreted_ops << "\n";
            std::cout << "jit blocks run: " << s.jit_blocks << "\n";
            std::cout << "jit compiles: " << machine.jit()->compiled_count() << "\n";
            std::cout << "gc runs: " << s.gc_collections << "\n";
            std::cout << "live objects: " << h.live_objects() << "\n";
            std::cout << "heap bytes: " << h.live_bytes() << " / " << h.capacity() << "\n";
        }
        return machine.exit_code();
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
// do not ask
// tbh same
