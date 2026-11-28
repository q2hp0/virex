#pragma once

#include "common/json_writer.h"
#include "lsp/document.h"
#include "lsp/symbols.h"
#include "lsp/workspace_symbols.h"

#include <cstddef>
#include <vector>

namespace virex {
namespace lsp {

// reference-count code lenses for module level declarations. the count is a
// lexical scan of open buffers, so it is useful without claiming full data
// flow or a workspace index on disk. there is no command attached.
json_value code_lenses_to_json(const document& doc, const symbol_index& symbols,
                               const std::vector<symbol_document>& documents);

} // namespace lsp
} // namespace virex
