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
    std::vector<std::string> interfaces;
};

// one method promised by an interface. the receiver is the first parameter,
// so arity counts it and matches a record method's function arity directly.
struct interface_method_decl {
    std::string name;
    std::uint16_t arity = 0;
    // encoded descriptors parallel to the parameter list, including self.
    std::vector<std::string> param_types;
    std::string return_type;
};

struct interface_decl {
    std::string name;
    std::vector<interface_method_decl> methods;
};

// one module being compiled. prefix is the mangle namespace ("m0", "m1", ...)
// and is empty for the classic single file compile.
struct module_compile_context {
    std::string module_name;
    std::string prefix;
    // path stored in the artifact's file table, relative to the entry directory
    std::string source_name;
    std::uint32_t global_base = 0;
    std::vector<std::pair<std::string, std::string>> visible_functions;
    // local type name -> mangled type name, from direct imports
    std::vector<std::pair<std::string, std::string>> visible_types;
    // interfaces exported by direct imports. declarations are compile time
    // only, so the definitions travel with the context instead of the artifact.
    std::vector<interface_decl> visible_interfaces;
    // an editor buffer may name a type the server has not loaded yet. lenient
    // analysis keeps that name unresolved instead of reporting a false error.
    bool lenient_types = false;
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
        std::uint16_t min_arity = 0;
        std::uint16_t locals = 0;
        std::string body;
    };
    struct type_decl {
        std::string name;
        std::vector<std::string> fields;
        // encoded descriptor per field, parallel to fields. empty means any.
        std::vector<std::string> field_types;
        std::vector<std::pair<std::string, std::string>> methods;
        // interface names this type promises to satisfy
        std::vector<std::string> implements;
    };
    std::vector<function> functions;
    std::vector<type_decl> types;
    std::vector<interface_decl> interfaces;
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
program link_module_units(std::vector<module_unit> units, std::size_t entry,
                          const std::string& program_name);

// read, resolve, and compile an entry .vx file plus everything it imports.
program compile_module_file(const std::string& entry_path,
                            const module_options& options = {});

} // namespace virex
