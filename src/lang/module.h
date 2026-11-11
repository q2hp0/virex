#pragma once

#include "bytecode/program.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace virex {

struct module_options {
    std::vector<std::string> include_dirs;
};

// top level declarations found without compiling. used by the loader to build
// the module graph and to expose function symbols to importers.
struct module_decls {
    std::vector<std::string> imports;
    std::vector<std::string> functions;
    std::vector<std::string> globals;
    std::vector<std::string> types;
};

// one module being compiled. prefix is the mangle namespace ("m0", "m1", ...)
// and is empty for the classic single file compile.
struct module_compile_context {
    std::string module_name;
    std::string prefix;
    std::string source_name;
    std::uint32_t global_base = 0;
    std::vector<std::pair<std::string, std::string>> visible_functions;
    // local type name -> mangled type name, from direct imports
    std::vector<std::pair<std::string, std::string>> visible_types;
    bool require_main = false;
};

// code and metadata for one compiled module, before linking. function names
// and internal labels are already mangled.
struct module_unit {
    std::string module_name;
    std::string prefix;
    std::string source_name;
    std::string main_function;
    std::string init_name;
    bool has_globals = false;
    std::uint32_t global_count = 0;

    struct function {
        std::string name;
        std::uint16_t arity = 0;
        std::uint16_t locals = 0;
        std::string body;
    };
    struct type_decl {
        std::string name;
        std::vector<std::string> fields;
        std::vector<std::pair<std::string, std::string>> methods;
    };
    std::vector<function> functions;
    std::vector<type_decl> types;
    std::string init_body;
};

module_decls scan_module(const std::string& source);

// compile one module with no file access. visible_functions is the set of
// function names provided by its direct imports.
module_unit compile_module(const std::string& source,
                           const module_compile_context& context);

// combine compiled modules into a single program. entry indexes the unit whose
// main runs. global initialisers run in unit order, which the loader keeps
// dependency first.
// yes this is a hack
program link_module_units(std::vector<module_unit> units, std::size_t entry,
                          const std::string& program_name);

// read, resolve, and compile an entry .vx file plus everything it imports.
// dont judge me
program compile_module_file(const std::string& entry_path,
                            const module_options& options = {});

} // namespace virex
// future me problem
// it compiles so whatever
