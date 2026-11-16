#pragma once

#include "lsp/diagnostics.h"
#include "lsp/document.h"
#include "lsp/symbols.h"

#include <vector>

namespace virex {
namespace lsp {

// flat view of everything the server knows about a buffer after an edit.
struct document_analysis {
    symbol_index symbols;
    std::vector<diagnostic> diagnostics;
};

document_analysis analyze_document(const document& doc);

} // namespace lsp
} // namespace virex
