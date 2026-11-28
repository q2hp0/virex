#pragma once

#include "common/json_writer.h"
#include "lsp/document.h"
#include "lsp/symbols.h"
#include "lsp/workspace_symbols.h"

#include <cstddef>
#include <vector>

namespace virex {
namespace lsp {

// all identifier tokens in the buffer that match the word under the cursor.
// comments and strings are ignored by the scanner, so prose does not show up
// as a reference.
json_value references_to_json(const document& doc, const symbol_index& symbols,
                              std::size_t offset, bool include_declaration);

// same lookup across every open buffer. local declarations stay buffer local,
// while module level declarations search all buffers because imports can use
// them from anywhere in the workspace.
json_value references_in_documents(
    const std::vector<symbol_document>& documents,
    const symbol_document& current, std::size_t offset,
    bool include_declaration);

json_value document_highlights_to_json(const document& doc,
                                       std::size_t offset);

} // namespace lsp
} // namespace virex
