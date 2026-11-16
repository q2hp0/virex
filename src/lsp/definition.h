#pragma once

#include "common/json_writer.h"
#include "lsp/document.h"
#include "lsp/symbols.h"

#include <cstddef>

namespace virex {
namespace lsp {

// location of the declaration that the identifier at offset resolves to, or
// null for builtins and natives because they have no source location.
json_value definition_at(const document& doc, const symbol_index& symbols,
                         std::size_t offset);

} // namespace lsp
} // namespace virex
