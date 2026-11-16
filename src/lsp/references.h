#pragma once

#include "common/json_writer.h"
#include "lsp/document.h"
#include "lsp/symbols.h"

#include <cstddef>

namespace virex {
namespace lsp {

// all identifier tokens in the buffer that match the word under the cursor.
// comments and strings are ignored by the scanner, so prose does not show up
// as a reference.
json_value references_to_json(const document& doc, const symbol_index& symbols,
                              std::size_t offset, bool include_declaration);

json_value document_highlights_to_json(const document& doc,
                                       std::size_t offset);

} // namespace lsp
} // namespace virex
