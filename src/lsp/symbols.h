#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace virex {
namespace lsp {

enum class symbol_kind {
    function,
    method,
    type,
    interface,
    global,
    local,
    parameter,
    field,
};

struct symbol {
    std::string name;
    symbol_kind kind = symbol_kind::local;
    std::size_t offset = 0;
    std::size_t length = 0;
    // brace depth where the declaration appears. zero is the module level.
    std::size_t depth = 0;
    // declaration text for hover, already collapsed onto one line.
    std::string detail;
};

struct identifier_occurrence {
    std::size_t offset = 0;
    std::size_t length = 0;
};

// a lexical symbol table. it never resolves types or checks a call, it only
// records where names are declared so hover, completion and definition can
// answer before a full compile succeeds.
struct symbol_index {
    std::vector<symbol> all;

    void add(symbol entry);
    void sort_by_offset();

    const symbol* at(std::size_t offset) const;
    // finds the declaration a use at offset most likely refers to. locals and
    // parameters win over globals, and a later function still resolves because
    // module functions may be called before their definition.
    const symbol* resolve(const std::string& name, std::size_t offset) const;
};

symbol_index scan_symbols(const std::string& source);

// every identifier token matching name, skipping comments and strings. used by
// references and document highlights so prose does not count as code.
std::vector<identifier_occurrence> identifier_occurrences(
    const std::string& source, const std::string& name);

// lsp symbol kind values from the specification.
int lsp_symbol_kind(symbol_kind kind);
const char* symbol_kind_name(symbol_kind kind);

} // namespace lsp
} // namespace virex
