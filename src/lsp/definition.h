#pragma once

#include "common/json_writer.h"
#include "lsp/document.h"
#include "lsp/symbols.h"
#include "lsp/workspace_symbols.h"

#include <cstddef>
#include <vector>

namespace virex {
namespace lsp {

// location of the declaration that the identifier at offset resolves to, or
// null for builtins and natives because they have no source location.
json_value definition_at(const document& doc, const symbol_index& symbols,
                         std::size_t offset);

// same lookup, but module level declarations from every open buffer are also
// considered when the current buffer cannot resolve the word locally. local
// answers stay a single location; cross file answers are a location array so
// clients can show multiple matches.
json_value definition_in_documents(
    const std::vector<symbol_document>& documents,
    const symbol_document& current, std::size_t offset);

} // namespace lsp
} // namespace virex
