#pragma once

#include "common/json_writer.h"
#include "lsp/document.h"
#include "lsp/symbols.h"

#include <cstddef>

namespace virex {
namespace lsp {

// returns a hover object for the identifier at offset, or null when the word
// is not a declaration the server knows about.
json_value hover_at(const document& doc, const symbol_index& symbols,
                    std::size_t offset);

} // namespace lsp
} // namespace virex
