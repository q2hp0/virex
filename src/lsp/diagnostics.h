#pragma once

#include "common/json_writer.h"
#include "lsp/document.h"
#include "lsp/protocol.h"

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace virex {
namespace lsp {

struct diagnostic {
    std::string message;
    std::size_t line = 0;
    std::size_t column = 0;
    int severity = 1;
    std::string source = "virex";
    std::string code;
};

// compiles the buffer without requiring an entry point. the compiler stops at
// the first problem, so one diagnostic is the honest answer until it can
// recover and continue. imported names can be supplied because the server's
// analysis pass resolves them before the strict compile.
std::vector<diagnostic> compile_diagnostics(
    const std::string& source, const std::string& source_name,
    const std::vector<std::pair<std::string, std::string>>& visible_functions =
        {},
    const std::vector<std::pair<std::string, std::string>>& visible_types = {});

json_value diagnostics_to_json(const std::vector<diagnostic>& diagnostics);

// document aware form. compiler columns count bytes, while lsp positions count
// utf-16 units, so a non-ascii line needs the buffer to map the two.
json_value diagnostics_to_json(const document& doc,
                               const std::vector<diagnostic>& diagnostics);

} // namespace lsp
} // namespace virex
