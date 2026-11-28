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
#include "lsp/formatting.h"
#include "lsp/server.h"
#include "module/encoder.h"
#include "module/vxc_format.h"
#include "stdlib/builtins.h"
#include "stdlib/native/fs/fs_io.h"
#include "stdlib/native/native.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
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
        << "  bind <manifest>  generate c++/virex bindings from a .vxbind.json manifest\n"
        << "  pkg list|check|path <name>  inspect pure-virex modules under stdlib/\n"
        << "  fmt [--check|--write] file|-  format .vx source with the lsp formatter\n"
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
        << "  --no-process     disable process_run/process_shell natives\n"
        << "  --no-fs-read     disable filesystem read natives\n"
        << "  --no-fs-write    disable filesystem write natives\n"
        << "  --no-net         disable network natives\n"
        << "  --no-env         disable environment mutation and env-reading natives covered by policy\n"
        << "  --sandbox        disable process, fs read/write, net and env mutation/access covered by policy\n"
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
    virex::program p;
    if (ends_with(path, ".vxc") || ends_with(path, ".vxbc")) {
        virex::vxc_module mod;
        if (!virex::read_vxc(path, mod)) {
            throw std::runtime_error("cannot read module " + path);
        }
        p = virex::vxc_to_program(mod);
        if (p.functions.empty()) {
            throw std::runtime_error(path + ": module has no function table");
        }
    } else if (ends_with(path, ".vx")) {
        p = virex::compile_module_file(path, options);
    } else {
        std::string source;
        if (!read_file(path, source)) {
            throw std::runtime_error("cannot read " + path);
        }
        p = virex::assemble(source, path);
    }
    // stale native slots in a saved module are repaired by name before any
    // caller runs the verifier. source compiles already carry current ids.
    (void)virex::relocate_native_slots(p);
    return p;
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

static std::string trim_copy(std::string s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.erase(s.begin());
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.pop_back();
    return s;
}

static std::string bind_norm_type(std::string t) {
    // trim
    while (!t.empty() && std::isspace(static_cast<unsigned char>(t.front()))) t.erase(t.begin());
    while (!t.empty() && std::isspace(static_cast<unsigned char>(t.back()))) t.pop_back();
    // collapse internal whitespace
    {
        std::string c; bool sp=false;
        for (unsigned char ch : t) {
            if (std::isspace(ch)) { sp=true; continue; }
            if (sp && !c.empty()) c.push_back(' ');
            sp=false; c.push_back(static_cast<char>(ch));
        }
        t = c;
    }
    // strip common qualifiers/prefixes
    for (;;) {
        bool changed = false;
        for (const char* pfx : {"const ", "volatile ", "struct ", "class ", "enum "}) {
            std::string p(pfx);
            if (t.rfind(p, 0) == 0) { t = trim_copy(t.substr(p.size())); changed = true; }
        }
        if (!changed) break;
    }
    while (!t.empty() && (t.back()=='&' || t.back()=='*' || std::isspace(static_cast<unsigned char>(t.back())))) t.pop_back();
    t = trim_copy(t);
    // strip leading :: for global scope
    if (t.rfind("::", 0) == 0) t = t.substr(2);
    if (t == "i64" || t == "int64" || t == "int64_t" || t == "std::int64_t" ||
        t == "int32_t" || t == "std::int32_t" ||
        t == "int16_t" || t == "std::int16_t" ||
        t == "int8_t" || t == "std::int8_t" ||
        t == "uint64_t" || t == "std::uint64_t" ||
        t == "uint32_t" || t == "std::uint32_t" ||
        t == "uint16_t" || t == "std::uint16_t" ||
        t == "uint8_t" || t == "std::uint8_t" ||
        t == "size_t" || t == "std::size_t" ||
        t == "signed" || t == "signed int" ||
        t == "short" || t == "short int" ||
        t == "long" || t == "long int" || t == "long long" ||
        t == "long long int" ||
        t == "unsigned" || t == "unsigned int" ||
        t == "unsigned short" || t == "unsigned short int" ||
        t == "unsigned long" || t == "unsigned long int" ||
        t == "unsigned long long" || t == "unsigned long long int") return "int";
    if (t == "f64" || t == "f32" || t == "double" || t == "float") return "float";
    if (t == "boolean") return "bool";
    if (t == "str" || t == "std::string" || t == "string") return "string";
    if (t == "bytes" || t == "byte[]" || t == "std::vector<uint8_t>" || t == "std::vector<std::uint8_t>") return "bytes";
    if (t == "handle" || t == "opaque" || t == "intptr" || t == "uintptr" || t == "void*" || t == "std::intptr_t" || t == "std::uintptr_t") return "handle";
    if (t == "int" || t == "bool" || t == "void") return t;
    return {};
}

static bool bind_valid_ident(const std::string& s) {
    if (s.empty()) return false;
    unsigned char c0 = static_cast<unsigned char>(s[0]);
    if (!std::isalpha(c0) && c0 != '_') return false;
    for (unsigned char c : s) {
        if (!std::isalnum(c) && c != '_') return false;
    }
    return true;
}

static bool bind_valid_cap(const std::string& c) {
    return c == "fs_read" || c == "fs_write" || c == "net" ||
           c == "process" || c == "env";
}

// keep this tiny on purpose: header scanning is a convenience, not a c++ parser.
// supported forms: VIREX_BIND caps: net, fs_read / cap=fs_write
static void bind_collect_caps(const std::string& text,
                              std::vector<std::string>& caps) {
    const std::string marker = "VIREX_BIND";
    const std::size_t marker_at = text.find(marker);
    if (marker_at == std::string::npos) return;
    const std::string tail = text.substr(marker_at + marker.size());
    static const char* keys[] = {"caps:", "cap:", "caps=", "cap="};
    std::size_t found = std::string::npos;
    std::size_t key_size = 0;
    for (const char* key : keys) {
        const std::size_t at = tail.find(key);
        if (at != std::string::npos && at < found) {
            found = at;
            key_size = std::string(key).size();
        }
    }
    if (found == std::string::npos) return;
    std::string value = tail.substr(found + key_size);
    const std::size_t block_end = value.find("*/");
    if (block_end != std::string::npos) value = value.substr(0, block_end);
    std::string token;
    auto flush = [&]() {
        if (bind_valid_cap(token)) {
            bool seen = false;
            for (const std::string& old : caps) {
                if (old == token) {
                    seen = true;
                    break;
                }
            }
            if (!seen) caps.push_back(token);
        }
        token.clear();
    };
    for (const unsigned char ch : value) {
        if (std::isalnum(ch) || ch == '_') {
            token.push_back(static_cast<char>(ch));
        } else {
            flush();
        }
    }
    flush();
}

// a tiny brace/namespace tracker. good enough for plain `namespace foo {`
// headers, not for preprocessor tricks or multiple namespaces per line.
static void bind_track_namespaces(const std::string& line,
                                  std::vector<std::string>& namespaces,
                                  std::vector<int>& namespace_depths,
                                  int& brace_depth) {
    std::string clean;
    for (std::size_t i = 0; i < line.size(); ++i) {
        if (line[i] == '/' && i + 1 < line.size() && line[i + 1] == '/') break;
        clean.push_back(line[i]);
    }
    const std::size_t at = clean.find("namespace");
    std::string ns_name;
    if (at != std::string::npos && clean.find('{', at) != std::string::npos) {
        std::size_t p = at + std::string("namespace").size();
        while (p < clean.size() && std::isspace(static_cast<unsigned char>(clean[p]))) ++p;
        while (p < clean.size()) {
            const unsigned char c = static_cast<unsigned char>(clean[p]);
            if (std::isalnum(c) || c == '_') {
                ns_name.push_back(static_cast<char>(c));
                ++p;
                continue;
            }
            if (c == ':' && p + 1 < clean.size() && clean[p + 1] == ':') {
                ns_name.push_back(':');
                ns_name.push_back(':');
                p += 2;
                continue;
            }
            break;
        }
    }
    for (const char c : clean) {
        if (c == '{') {
            ++brace_depth;
        } else if (c == '}') {
            while (!namespace_depths.empty() && namespace_depths.back() == brace_depth) {
                namespace_depths.pop_back();
                namespaces.pop_back();
            }
            if (brace_depth > 0) --brace_depth;
        }
    }
    if (!ns_name.empty()) {
        namespaces.push_back(ns_name);
        namespace_depths.push_back(brace_depth);
    }
}

struct scanned_bind_fn {
    std::string name;
    std::string ret;
    std::vector<std::pair<std::string,std::string>> params; // type,name
    std::vector<std::string> caps;
};

static std::vector<scanned_bind_fn> scan_virex_bind_header(const std::string& src) {
    std::vector<scanned_bind_fn> out;
    std::vector<std::string> lines;
    std::istringstream in(src);
    std::string line;
    while (std::getline(in, line)) lines.push_back(line);

    std::vector<std::string> namespaces;
    std::vector<int> namespace_depths;
    int brace_depth = 0;

    for (std::size_t li = 0; li < lines.size(); ++li) {
        line = lines[li];
        bind_track_namespaces(line, namespaces, namespace_depths, brace_depth);
        if (line.find("VIREX_BIND") == std::string::npos) continue;
        // collect a possible declaration: take line and maybe following lines until ';' or '{'
        std::string decl = line;
        while (decl.find(';') == std::string::npos && decl.find('{') == std::string::npos) {
            if (++li >= lines.size()) break;
            const std::string next = lines[li];
            bind_track_namespaces(next, namespaces, namespace_depths, brace_depth);
            decl += "\n" + next;
            if (next.find("VIREX_BIND") != std::string::npos) break;
        }
        const std::string annotation_text = decl;
        // remove comments and VIREX_BIND token
        {
            std::string cleaned;
            bool line_comment = false;
            bool block_comment = false;
            for (std::size_t i = 0; i < decl.size(); ++i) {
                if (line_comment) { if (decl[i]=='\n') line_comment=false; continue; }
                if (block_comment) {
                    if (decl[i]=='*' && i+1<decl.size() && decl[i+1]=='/') { block_comment=false; ++i; }
                    continue;
                }
                if (decl[i]=='/' && i+1<decl.size() && decl[i+1]=='/') { line_comment=true; ++i; continue; }
                if (decl[i]=='/' && i+1<decl.size() && decl[i+1]=='*') { block_comment=true; ++i; continue; }
                cleaned.push_back(decl[i]);
            }
            decl = cleaned;
        }
        // remove VIREX_BIND occurrences
        for (;;) {
            auto pos = decl.find("VIREX_BIND");
            if (pos == std::string::npos) break;
            decl.erase(pos, std::string("VIREX_BIND").size());
        }
        // trim at ; or {
        auto semi = decl.find(';');
        auto brace = decl.find('{');
        auto cut = std::min(semi == std::string::npos ? decl.size() : semi,
                            brace == std::string::npos ? decl.size() : brace);
        decl = trim_copy(decl.substr(0, cut));
        // parse: <ret> <qualified-name>(<params>)
        auto lp = decl.find('(');
        auto rp = decl.rfind(')');
        if (lp == std::string::npos || rp == std::string::npos || rp < lp) continue;
        std::string before = trim_copy(decl.substr(0, lp));
        std::string params_str = decl.substr(lp+1, rp-lp-1);
        // fname is the trailing qualified identifier (allows ::)
        auto is_name_char = [](unsigned char c) { return std::isalnum(c) || c == '_' || c == ':'; };
        std::size_t end = before.size();
        while (end > 0 && std::isspace(static_cast<unsigned char>(before[end-1]))) --end;
        std::size_t start = end;
        while (start > 0 && is_name_char(static_cast<unsigned char>(before[start-1]))) --start;
        std::string fname = trim_copy(before.substr(start, end - start));
        std::string rtype = trim_copy(before.substr(0, start));
        // clean return type: drop trailing * & whitespace
        while (!rtype.empty()) {
            char c = rtype.back();
            if (c=='*' || c=='&' || std::isspace(static_cast<unsigned char>(c))) { rtype.pop_back(); continue; }
            break;
        }
        rtype = trim_copy(rtype);
        if (fname.empty() || rtype.empty()) continue;
        // normalize return type - try full type first for multi-token cases
        std::string ret_norm = bind_norm_type(rtype);
        if (ret_norm.empty()) {
            // try last token
            auto rsp = rtype.find_last_of(" \t:");
            std::string ret_token = rsp == std::string::npos ? rtype : trim_copy(rtype.substr(rsp+1));
            ret_norm = bind_norm_type(ret_token);
            if (ret_norm.empty() && ret_token == "void") ret_norm = "void";
        }
        scanned_bind_fn fn;
        fn.name = fname;
        if (!namespaces.empty()) {
            std::string prefix;
            for (const auto& part : namespaces) {
                if (!prefix.empty()) prefix += "::";
                prefix += part;
            }
            fn.name = prefix + "::" + fname;
        }
        fn.ret = ret_norm;
        bind_collect_caps(annotation_text, fn.caps);
        // params
        std::istringstream ps(params_str);
        std::string part;
        bool params_ok = true;
        while (std::getline(ps, part, ',')) {
            part = trim_copy(part);
            if (part.empty() || part == "void") continue;
            auto eq = part.find('=');
            if (eq != std::string::npos) part = trim_copy(part.substr(0,eq));
            // param name is trailing identifier
            std::size_t pend = part.size();
            while (pend > 0 && std::isspace(static_cast<unsigned char>(part[pend-1]))) --pend;
            std::size_t pstart = pend;
            while (pstart > 0 && (std::isalnum(static_cast<unsigned char>(part[pstart-1])) || part[pstart-1]=='_')) --pstart;
            std::string pname = trim_copy(part.substr(pstart, pend-pstart));
            std::string ptype = trim_copy(part.substr(0, pstart));
            while (!ptype.empty()) {
                char c = ptype.back();
                if (c=='*'||c=='&'||std::isspace(static_cast<unsigned char>(c))) { ptype.pop_back(); continue; }
                break;
            }
            ptype = trim_copy(ptype);
            std::string pnorm = bind_norm_type(ptype);
            if (pnorm.empty()) {
                auto tsp = ptype.find_last_of(" \t:");
                std::string ptoken = tsp == std::string::npos ? ptype : trim_copy(ptype.substr(tsp+1));
                pnorm = bind_norm_type(ptoken);
            }
            if (pnorm.empty()) { params_ok = false; break; }
            if (pname.empty() || !bind_valid_ident(pname)) pname = "arg" + std::to_string(fn.params.size());
            fn.params.push_back({pnorm, pname});
        }
        if (!params_ok || fn.ret.empty()) continue;
        out.push_back(std::move(fn));
    }
    return out;
}

static int run_bind_command(int argc, char** argv) {
    std::string manifest_path;
    std::string out_dir;
    std::string emit_cpp;
    std::string emit_vx;
    std::string scan_header;
    std::string module_name_override;
    std::string scan_out;
    for (int i = 2; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--out-dir") {
            if (++i >= argc) throw std::runtime_error("--out-dir needs a path");
            out_dir = argv[i];
        } else if (a == "--emit-cpp") {
            if (++i >= argc) throw std::runtime_error("--emit-cpp needs a path");
            emit_cpp = argv[i];
        } else if (a == "--emit-vx") {
            if (++i >= argc) throw std::runtime_error("--emit-vx needs a path");
            emit_vx = argv[i];
        } else if (a == "--scan-header") {
            if (++i >= argc) throw std::runtime_error("--scan-header needs a path");
            scan_header = argv[i];
        } else if (a == "--module") {
            if (++i >= argc) throw std::runtime_error("--module needs a name");
            module_name_override = argv[i];
        } else if (a == "--scan-out") {
            if (++i >= argc) throw std::runtime_error("--scan-out needs a path");
            scan_out = argv[i];
        } else if (a == "--help" || a == "-h") {
            std::cout
                << "virex bind <manifest.vxbind.json> [options]\n"
                << "  --out-dir dir      output directory (default: alongside manifest)\n"
                << "  --emit-cpp file    output c++ glue file\n"
                << "  --emit-vx file     output virex wrapper file\n"
                << "  --scan-header file scan c++ header for VIREX_BIND annotations\n"
                << "  --module name      module name when scanning header\n"
                << "  --scan-out file    write generated manifest when scanning\n";
            return 0;
        } else if (!a.empty() && a[0] == '-') {
            throw std::runtime_error("unknown bind option: " + a);
        } else if (manifest_path.empty()) {
            manifest_path = a;
        } else {
            throw std::runtime_error("unexpected bind argument: " + a);
        }
    }

    auto ensure_parent_dir = [](const std::string& path) {
        const std::filesystem::path p(path);
        if (p.has_parent_path()) std::filesystem::create_directories(p.parent_path());
    };

    virex::json_value root;
    std::string err;
    std::filesystem::path mpath;
    if (!scan_header.empty()) {
        std::ifstream hin(scan_header);
        if (!hin) throw std::runtime_error("cannot read " + scan_header);
        std::ostringstream hss; hss << hin.rdbuf();
        auto scanned = scan_virex_bind_header(hss.str());
        if (scanned.empty()) throw std::runtime_error("no VIREX_BIND functions found in " + scan_header);
        std::string modname = module_name_override;
        if (modname.empty()) {
            modname = std::filesystem::path(scan_header).stem().string();
        }
        root = virex::json_value::make_object();
        root.set("module", virex::json_value::make_string(modname));
        root.set("header", virex::json_value::make_string(std::filesystem::path(scan_header).filename().string()));
        virex::json_value farr = virex::json_value::make_array();
        for (const auto& fn : scanned) {
            std::string simple = fn.name;
            auto nspos = simple.rfind("::");
            if (nspos != std::string::npos) simple = simple.substr(nspos + 2);
            virex::json_value fo = virex::json_value::make_object();
            fo.set("name", virex::json_value::make_string(simple));
            fo.set("cpp", virex::json_value::make_string(fn.name));
            fo.set("virex", virex::json_value::make_string(simple));
            virex::json_value ps = virex::json_value::make_array();
            for (const auto& p : fn.params) {
                virex::json_value po = virex::json_value::make_object();
                po.set("name", virex::json_value::make_string(p.second));
                po.set("type", virex::json_value::make_string(p.first));
                ps.push(std::move(po));
            }
            fo.set("params", std::move(ps));
            fo.set("return", virex::json_value::make_string(fn.ret));
            if (!fn.caps.empty()) {
                virex::json_value cs = virex::json_value::make_array();
                for (const auto& cap : fn.caps) cs.push(virex::json_value::make_string(cap));
                fo.set("caps", std::move(cs));
            }
            farr.push(std::move(fo));
        }
        root.set("functions", std::move(farr));
        if (!scan_out.empty()) {
            ensure_parent_dir(scan_out);
            std::ofstream sout(scan_out);
            if (!sout) throw std::runtime_error("cannot write " + scan_out);
            sout << root.dump(2) << "\n";
            std::cout << "generated: " << scan_out << "\n";
        }
        mpath = manifest_path.empty() ? std::filesystem::path(scan_header) : std::filesystem::path(manifest_path);
        if (manifest_path.empty()) manifest_path = scan_header;
    } else {
        if (manifest_path.empty()) {
            throw std::runtime_error("virex bind needs a manifest path (or --scan-header)");
        }
        std::ifstream in(manifest_path);
        if (!in) throw std::runtime_error("cannot read " + manifest_path);
        std::ostringstream ss;
        ss << in.rdbuf();
        if (!virex::json_value::parse(ss.str(), root, err)) {
            throw std::runtime_error("invalid manifest json: " + err);
        }
        if (!root.is_object()) throw std::runtime_error("manifest root must be object");
        mpath = std::filesystem::path(manifest_path);
    }

    auto get_str = [&](const char* k, bool req) -> std::string {
        const virex::json_value* v = root.find(k);
        if (v == nullptr || !v->is_string()) {
            if (req) throw std::runtime_error(std::string("manifest missing string: ") + k);
            return {};
        }
        return v->as_string();
    };

    std::string mod = get_str("module", true);
    std::string header = get_str("header", false);
    std::string ns = get_str("namespace", false);
    if (!bind_valid_ident(mod)) throw std::runtime_error("invalid module name: " + mod);

    const virex::json_value* fns = root.find("functions");
    if (fns == nullptr || !fns->is_array()) {
        throw std::runtime_error("manifest missing functions array");
    }

    struct fn_spec {
        std::string name;
        std::string cpp;
        std::string virex_name;
        std::vector<std::string> params;
        std::vector<std::string> param_names;
        std::vector<std::string> caps;
        std::string ret;
    };
    auto parse_caps = [](const virex::json_value& item, std::vector<std::string>& caps) {
        auto add_cap = [&](const std::string& c) {
            const std::string x = trim_copy(c);
            if (x == "fs_read" || x == "fs_write" || x == "net" || x == "process" || x == "env") {
                caps.push_back(x);
            } else if (!x.empty()) {
                throw std::runtime_error("unsupported capability: " + x);
            }
        };
        const virex::json_value* v = item.find("caps");
        if (v == nullptr) v = item.find("capabilities");
        if (v == nullptr) v = item.find("cap");
        if (v == nullptr) return;
        if (v->is_string()) { add_cap(v->as_string()); return; }
        if (v->is_array()) {
            for (const auto& c : v->items()) {
                if (!c.is_string()) throw std::runtime_error("capability must be string");
                add_cap(c.as_string());
            }
            return;
        }
        throw std::runtime_error("caps/cap must be string or array");
    };
    std::vector<fn_spec> specs;
    for (const auto& item : fns->items()) {
        if (!item.is_object()) throw std::runtime_error("function entry must be object");
        fn_spec s;
        const virex::json_value* v;
        v = item.find("name"); if (!v || !v->is_string()) throw std::runtime_error("function missing name"); s.name = v->as_string();
        v = item.find("cpp"); if (!v || !v->is_string()) throw std::runtime_error("function missing cpp"); s.cpp = v->as_string();
        v = item.find("virex"); s.virex_name = (v && v->is_string()) ? v->as_string() : s.name;
        v = item.find("return"); if (!v || !v->is_string()) throw std::runtime_error("function missing return"); s.ret = bind_norm_type(v->as_string());
        v = item.find("params");
        if (!v || !v->is_array()) throw std::runtime_error("function missing params array");
        for (std::size_t pi = 0; pi < v->items().size(); ++pi) {
            const auto& p = v->items()[pi];
            if (p.is_string()) {
                s.params.push_back(bind_norm_type(p.as_string()));
                s.param_names.push_back("arg" + std::to_string(pi));
            } else if (p.is_object()) {
                const auto* pt = p.find("type");
                const auto* pn = p.find("name");
                if (!pt || !pt->is_string()) throw std::runtime_error("param object missing type: " + s.name);
                std::string ptype = bind_norm_type(pt->as_string());
                std::string pname = (pn && pn->is_string()) ? pn->as_string() : ("arg" + std::to_string(pi));
                if (!bind_valid_ident(pname)) pname = "arg" + std::to_string(pi);
                s.params.push_back(std::move(ptype));
                s.param_names.push_back(std::move(pname));
            } else {
                throw std::runtime_error("param must be string or object: " + s.name);
            }
        }
        parse_caps(item, s.caps);
        if (!bind_valid_ident(s.virex_name)) throw std::runtime_error("invalid virex function name: " + s.virex_name);
        if (s.ret.empty()) throw std::runtime_error("unsupported return type in function " + s.name);
        for (const auto& p : s.params) {
            if (p.empty()) throw std::runtime_error("unsupported param type in function " + s.name);
        }
        for (const auto& prev : specs) {
            if (prev.virex_name == s.virex_name) throw std::runtime_error("duplicate virex function name: " + s.virex_name);
        }
        specs.push_back(std::move(s));
    }

    std::filesystem::path base = out_dir.empty() ? mpath.parent_path() : std::filesystem::path(out_dir);
    if (base.empty()) base = ".";
    std::filesystem::create_directories(base);
    if (emit_cpp.empty()) emit_cpp = (base / (mod + "_vxbind.cpp")).string();
    if (emit_vx.empty()) emit_vx = (base / (mod + "_vxbind.vx")).string();

    bool needs_want_str = false;
    for (const auto& s : specs) {
        for (const auto& p : s.params) {
            if (p == "string" || p == "bytes") needs_want_str = true;
        }
    }

    std::ostringstream cpp;
    cpp << "// generated by virex bind - do not hand-edit casually\n";
    cpp << "#include \"stdlib/native/native.h\"\n";
    cpp << "#include \"stdlib/numeric/numeric.h\"\n";
    cpp << "#include \"gc/heap/heap.h\"\n";
    cpp << "#include \"common/error.h\"\n";
    cpp << "#include <cstdint>\n";
    cpp << "#include <string>\n";
    cpp << "#include <vector>\n";
    if (!header.empty()) cpp << "#include \"" << header << "\"\n";
    cpp << "\nnamespace virex {\nnamespace generated {\n\n";
    if (needs_want_str) {
        cpp << "static std::string want_str(native_context& ctx, value v, const char* what) {\n";
        cpp << "    object_header* o = ctx.h.object_of(v);\n";
        cpp << "    if (o == nullptr || o->kind != obj_kind::string) {\n";
        cpp << "        throw vm_error(std::string(what) + \" expects a string\", ctx.pc);\n";
        cpp << "    }\n";
        cpp << "    return std::string(string_data(o), o->length);\n";
        cpp << "}\n\n";
    }

    for (const auto& s : specs) {
        cpp << "static value vxbind_" << s.virex_name << "(native_context& ctx, const value* args, std::size_t argc) {\n";
        cpp << "    (void)ctx; (void)args; (void)argc;\n";
        cpp << "    if (argc != " << s.params.size() << ") {\n";
        cpp << "        throw vm_error(\"" << s.virex_name << " expects " << s.params.size() << " argument(s)\", ctx.pc);\n";
        cpp << "    }\n";
        for (const auto& cap : s.caps) {
            if (cap == "fs_read") cpp << "    if (!ctx.allow_fs_read) throw vm_error(\"" << s.virex_name << " is disabled by sandbox policy\", ctx.pc, \"security\");\n";
            else if (cap == "fs_write") cpp << "    if (!ctx.allow_fs_write) throw vm_error(\"" << s.virex_name << " is disabled by sandbox policy\", ctx.pc, \"security\");\n";
            else if (cap == "net") cpp << "    if (!ctx.allow_net) throw vm_error(\"" << s.virex_name << " is disabled by sandbox policy\", ctx.pc, \"security\");\n";
            else if (cap == "process") cpp << "    if (!ctx.allow_process) throw vm_error(\"" << s.virex_name << " is disabled by sandbox policy\", ctx.pc, \"security\");\n";
            else if (cap == "env") cpp << "    if (!ctx.allow_env) throw vm_error(\"" << s.virex_name << " is disabled by sandbox policy\", ctx.pc, \"security\");\n";
        }
        for (std::size_t i = 0; i < s.params.size(); ++i) {
            const std::string& p = s.params[i];
            if (p == "int" || p == "handle") {
                cpp << "    if (!is_int(args[" << i << "])) throw vm_error(\"" << s.virex_name << " arg " << i << " expects " << p << "\", ctx.pc);\n";
                cpp << "    std::int64_t a" << i << " = int_of(args[" << i << "]);\n";
            } else if (p == "float") {
                cpp << "    const bool real" << i << " = is_real_value(args[" << i << "], ctx.h);\n";
                cpp << "    if (!is_int(args[" << i << "]) && !real" << i << ") throw vm_error(\"" << s.virex_name << " arg " << i << " expects float\", ctx.pc);\n";
                cpp << "    double a" << i << " = real" << i << " ? real_of_value(args[" << i << "], ctx.h, ctx.pc, \"" << s.virex_name << " arg " << i << "\") : static_cast<double>(int_of(args[" << i << "]));\n";
            } else if (p == "bool") {
                cpp << "    if (!is_int(args[" << i << "])) throw vm_error(\"" << s.virex_name << " arg " << i << " expects bool\", ctx.pc);\n";
                cpp << "    bool a" << i << " = int_of(args[" << i << "]) != 0;\n";
            } else if (p == "string" || p == "bytes") {
                cpp << "    std::string a" << i << " = want_str(ctx, args[" << i << "], \"" << s.virex_name << " arg " << i << "\");\n";
            }
        }
        cpp << "    ";
        if (s.ret != "void") cpp << "auto r = ";
        cpp << s.cpp << "(";
        for (std::size_t i = 0; i < s.params.size(); ++i) {
            if (i) cpp << ", ";
            cpp << "a" << i;
        }
        cpp << ");\n";
        if (s.ret == "void") {
            cpp << "    return null_value;\n";
        } else if (s.ret == "int" || s.ret == "handle") {
            cpp << "    return make_int(static_cast<std::int64_t>(r));\n";
        } else if (s.ret == "float") {
            cpp << "    return make_real_value(ctx.h, static_cast<double>(r));\n";
        } else if (s.ret == "bool") {
            cpp << "    return make_int(r ? 1 : 0);\n";
        } else if (s.ret == "string" || s.ret == "bytes") {
            cpp << "    return make_obj(ctx.h.alloc_string(r.data(), r.size()));\n";
        }
        cpp << "}\n\n";
    }

    cpp << "std::vector<native_entry> " << mod << "_vxbind_entries() {\n";
    cpp << "    return {\n";
    for (std::size_t i = 0; i < specs.size(); ++i) {
        const auto& s = specs[i];
        cpp << "        {\"" << s.virex_name << "\", " << s.params.size() << ", &vxbind_" << s.virex_name << ", " << s.params.size() << ", " << s.params.size() << "}";
        if (i + 1 < specs.size()) cpp << ",";
        cpp << "\n";
    }
    cpp << "    };\n";
    cpp << "}\n\n";
    cpp << "void register_" << mod << "_vxbind() {\n";
    cpp << "    register_native_entries(" << mod << "_vxbind_entries());\n";
    cpp << "}\n\n";
    cpp << "} // namespace generated\n} // namespace virex\n";

    {
        ensure_parent_dir(emit_cpp);
        std::ofstream out(emit_cpp);
        if (!out) throw std::runtime_error("cannot write " + emit_cpp);
        out << cpp.str();
    }

    auto vx_type = [](const std::string& t) -> std::string {
        if (t == "int" || t == "float" || t == "bool" || t == "string") return t;
        if (t == "bytes") return "string"; // bytes ABI currently string-backed
        if (t == "handle") return "int";
        return "any";
    };
    std::ostringstream vx;
    vx << "// generated by virex bind\n";
    vx << "// module: " << mod << "\n";
    if (!header.empty()) vx << "// c++ header: " << header << "\n";
    vx << "// register generated natives before running: virex::generated::register_" << mod << "_vxbind()\n\n";
    for (const auto& s : specs) {
        vx << "extern fn " << s.virex_name << "(";
        for (std::size_t i = 0; i < s.params.size(); ++i) {
            if (i) vx << ", ";
            vx << (i < s.param_names.size() ? s.param_names[i] : ("arg" + std::to_string(i)))
               << ": " << vx_type(s.params[i]);
        }
        vx << ")";
        if (s.ret != "void") {
            vx << ": " << vx_type(s.ret);
        }
        vx << ";\n";
    }
    {
        ensure_parent_dir(emit_vx);
        std::ofstream out(emit_vx);
        if (!out) throw std::runtime_error("cannot write " + emit_vx);
        out << vx.str();
    }

    std::cout << "generated: " << emit_cpp << "\n";
    std::cout << "generated: " << emit_vx << "\n";
    std::cout << "functions: " << specs.size() << "\n";
    std::cout << "register:  virex::generated::register_" << mod << "_vxbind()\n";
    return 0;
}

// the package command is intentionally small: it reports the stable module
// layout instead of fetching anything. imports still use -I, but tools can
// discover the directory without hard-coding every module name.
static int run_pkg_command(int argc, char** argv) {
    namespace fs = std::filesystem;
    std::string root = ".";
    std::string command;
    std::vector<std::string> positional;
    for (int i = 2; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--root") {
            if (++i >= argc) throw std::runtime_error("--root needs a path");
            root = argv[i];
        } else if (arg == "list" || arg == "check" || arg == "path") {
            command = arg;
        } else if (!arg.empty() && arg[0] == '-') {
            throw std::runtime_error("unknown pkg option: " + arg);
        } else {
            positional.push_back(arg);
        }
    }
    if (command.empty()) {
        throw std::runtime_error("pkg needs list, check or path");
    }
    if ((command == "path" && positional.size() != 1) ||
        (command != "path" && !positional.empty())) {
        throw std::runtime_error("bad arguments for pkg " + command);
    }

    const fs::path root_path(root);
    const fs::path stdlib_path = root_path / "stdlib";
    if (!fs::is_directory(stdlib_path)) {
        throw std::runtime_error("no stdlib directory under " + root);
    }

    std::vector<std::string> names;
    for (const fs::directory_entry& entry : fs::directory_iterator(stdlib_path)) {
        const std::string name = entry.path().filename().string();
        if (entry.is_directory() && !name.empty() && name[0] != '.') {
            names.push_back(name);
        }
    }
    std::sort(names.begin(), names.end());

    if (command == "list") {
        for (const std::string& name : names) {
            std::cout << name << "\n";
        }
        return 0;
    }

    if (command == "path") {
        const std::string& name = positional[0];
        const fs::path dir = stdlib_path / name / "src";
        if (!fs::is_directory(dir)) {
            throw std::runtime_error("unknown module: " + name);
        }
        std::cout << (fs::path("stdlib") / name / "src").generic_string() << "\n";
        return 0;
    }

    int bad = 0;
    for (const std::string& name : names) {
        const fs::path module_path = stdlib_path / name;
        const std::vector<std::pair<std::string, std::string>> required = {
            {"src/" + name + ".vx", "source"},
            {"tests/test_" + name + ".vx", "test"},
            {"tests/expected.txt", "expected output"},
            {"tests/run.sh", "test script"},
            {"docs/api.md", "api docs"},
            {"examples/basic.vx", "example"},
            {"readme.md", "readme"},
        };
        std::vector<std::string> problems;
        for (const auto& item : required) {
            if (!fs::is_regular_file(module_path / item.first)) {
                problems.push_back("missing " + item.first + " (" + item.second + ")");
            }
        }
        const fs::path source_path = module_path / ("src/" + name + ".vx");
        if (fs::is_regular_file(source_path)) {
            std::ifstream input(source_path, std::ios::binary);
            const std::string source((std::istreambuf_iterator<char>(input)),
                                     std::istreambuf_iterator<char>());
            try {
                // modules have no entry point by design, so analysis only has
                // to prove that the pure-virex source still parses.
                virex::module_compile_context context;
                context.source_name = source_path.generic_string();
                virex::compile_module(source, context);
            } catch (const std::exception& e) {
                problems.push_back(std::string("source does not compile: ") +
                                   e.what());
            }
        }

        // tests and examples are the public surface of a module, so a broken
        // import there should fail the same check that guards the source.
        virex::module_options options;
        options.include_dirs.push_back(
            fs::absolute(module_path / "src").generic_string());
        const std::vector<std::pair<std::string, std::string>> programs = {
            {"tests/test_" + name + ".vx", "test"},
            {"examples/basic.vx", "example"},
        };
        for (const auto& program : programs) {
            const fs::path program_path = module_path / program.first;
            if (!fs::is_regular_file(program_path)) {
                continue;
            }
            try {
                virex::compile_module_file(program_path.generic_string(), options);
            } catch (const std::exception& e) {
                problems.push_back(std::string(program.second +
                                               " does not compile: ") +
                                   e.what());
            }
        }

        if (problems.empty()) {
            std::cout << "ok " << name << "\n";
        } else {
            ++bad;
            std::cout << "bad " << name;
            for (const std::string& problem : problems) {
                std::cout << " | " << problem;
            }
            std::cout << "\n";
        }
    }
    std::cout << names.size() << " module(s) checked, " << bad << " bad\n";
    return bad == 0 ? 0 : 1;
}

// formatting is already implemented for the language server, so the cli just
// reads a file and prints or applies the same edits. --check is useful in ci
// because it needs no write permission and reports a nonzero status.
static int run_fmt_command(int argc, char** argv) {
    bool check = false;
    bool write = false;
    std::string path;
    for (int i = 2; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--check") {
            check = true;
        } else if (arg == "--write") {
            write = true;
        } else if (arg == "--help") {
            usage();
            return 0;
        } else if (arg == "-") {
            if (!path.empty()) {
                throw std::runtime_error("fmt accepts one file");
            }
            path = arg;
        } else if (!arg.empty() && arg[0] == '-') {
            throw std::runtime_error("unknown fmt option: " + arg);
        } else if (path.empty()) {
            path = arg;
        } else {
            throw std::runtime_error("fmt accepts one file");
        }
    }
    if (path.empty()) {
        throw std::runtime_error("fmt needs a file");
    }
    if (check && write) {
        throw std::runtime_error("fmt --check and --write cannot be combined");
    }

    std::string source;
    if (path == "-") {
        if (write) {
            throw std::runtime_error("fmt --write needs a file");
        }
        source.assign(std::istreambuf_iterator<char>(std::cin),
                      std::istreambuf_iterator<char>());
    } else {
        std::ifstream input(path, std::ios::binary);
        if (!input) {
            throw std::runtime_error("cannot read " + path);
        }
        source.assign(std::istreambuf_iterator<char>(input),
                      std::istreambuf_iterator<char>());
    }
    const std::string formatted = virex::lsp::format_source(source);

    if (check) {
        if (formatted != source) {
            std::cerr << "needs formatting: " << path << "\n";
            return 1;
        }
        std::cout << "ok " << path << "\n";
        return 0;
    }
    if (write) {
        if (formatted != source) {
            std::ofstream output(path, std::ios::binary | std::ios::trunc);
            if (!output) {
                throw std::runtime_error("cannot write " + path);
            }
            output.write(formatted.data(),
                         static_cast<std::streamsize>(formatted.size()));
            if (!output) {
                throw std::runtime_error("cannot write " + path);
            }
        }
        return 0;
    }
    std::cout << formatted;
    return 0;
}

int main(int argc, char** argv) {
    if (argc > 1 && std::string(argv[1]) == "lsp") {
        virex::lsp::server server;
        return server.run(std::cin, std::cout);
    }
    if (argc > 1 && std::string(argv[1]) == "bind") {
        try {
            return run_bind_command(argc, argv);
        } catch (const std::exception& e) {
            std::cerr << "bind error: " << e.what() << "\n";
            return 1;
        }
    }
    if (argc > 1 && std::string(argv[1]) == "pkg") {
        try {
            return run_pkg_command(argc, argv);
        } catch (const std::exception& e) {
            std::cerr << "pkg error: " << e.what() << "\n";
            return 1;
        }
    }
    if (argc > 1 && std::string(argv[1]) == "fmt") {
        try {
            return run_fmt_command(argc, argv);
        } catch (const std::exception& e) {
            std::cerr << "fmt error: " << e.what() << "\n";
            return 1;
        }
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
            } else if (a == "--no-process") {
                options.allow_process = false;
            } else if (a == "--no-fs-read") {
                options.allow_fs_read = false;
            } else if (a == "--no-fs-write") {
                options.allow_fs_write = false;
            } else if (a == "--no-net") {
                options.allow_net = false;
            } else if (a == "--no-env") {
                options.allow_env = false;
            } else if (a == "--sandbox") {
                options.allow_process = false;
                options.allow_fs_read = false;
                options.allow_fs_write = false;
                options.allow_net = false;
                options.allow_env = false;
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
