#pragma once

#include "common/json_writer.h"
#include "lsp/document.h"
#include "lsp/workspace_symbols.h"

#include <cstddef>
#include <vector>

namespace virex {
namespace lsp {

// lexical implementation lookup. an interface method points at every record
// method with the same name in the open buffers, and a record method points
// back at the interface declarations. plain functions only find siblings with
// the same name.
json_value implementation_locations(
    const std::vector<symbol_document>& documents,
    const symbol_document& current, std::size_t offset);

} // namespace lsp
} // namespace virex
