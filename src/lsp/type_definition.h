#pragma once

#include "common/json_writer.h"
#include "lsp/document.h"
#include "lsp/workspace_symbols.h"

#include <cstddef>
#include <vector>

namespace virex {
namespace lsp {

// lexical type lookup. the cursor may sit on a type name, on an annotated
// parameter or field, or inside a typed function signature. the result lists
// every record or interface declaration with that name in the open buffers.
json_value type_definition_locations(
    const std::vector<symbol_document>& documents,
    const symbol_document& current, std::size_t offset);

} // namespace lsp
} // namespace virex
